#include "texture_cubes.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/spin.hh"
#include "../../gallery/surfaces.hh"
#include "../../gallery/themes.hh"
#include "../../gallery/view3d.hh"
#include "../../screen/display.hh"

#include <neutrino/coordinates.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/math/basic.hh>
#include <euler/matrix/matrix.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own texture-mapped cube, not a port: procedural textures, lit by Lambert's
 *        law.
 *
 * After 3D_TMAP2.PAS by Jeroen Bouwens and Bas van Gaalen (1994) and Gardhage's texturecube.cpp.
 *
 * Demonstrates:
 * - Real-time affine texture mapping across 12 triangles forming a 3D solid cube.
 * - Backface culling via 2D screen cross product: (x1 - x0)(y2 - y0) - (y1 - y0)(x2 - x0).
 * - Scanline affine texture coordinate interpolation (du, dv).
 * - Directional Lambertian face lighting: I = ambient + diffuse · (N · L).
 * - 3 procedural 64x64 textures: Demoscene Checkerboard, Cyber Grid, and Concentric Target.
 */
class texture_cube_effect final : public canvas_effect {
public:
    texture_cube_effect();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "u(x) = u_L + (x - x_L)·du; v(x) = v_L + (x - x_L)·dv; c = tex[u & 63, v & 63]";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: a solid cube of affine texture-mapped triangles, its back faces culled, lit "
               "by Lambert's law.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    struct VertexUV {
        euler::vec3 <float> pos;
        euler::vec2 <float> uv;
    };

    /// A vertex on the screen, with its texture coordinates.
    struct screen_vertex {
        euler::point2 <float> position;
        euler::vec2 <float> uv;
    };

    struct Triangle {
        int v0, v1, v2;
        euler::vec3 <float> normal;
    };

    static constexpr int tex_size = 64;

    void init_palette();
    void generate_textures();
    void draw_textured_triangle(const screen_vertex& c0, const screen_vertex& c1, const screen_vertex& c2,
                                float light_intensity,
                                const neutrino::canvas_lock <neutrino::image_kind::indexed>& px);

    std::vector <VertexUV> m_vertices;
    std::vector <Triangle> m_triangles;

    // 3 procedural 64x64 textures
    static constexpr int num_textures = 3;
    std::array <std::array <std::uint8_t, tex_size * tex_size>, num_textures> m_textures{};

    int m_texture_idx = 0;
    bool m_enable_lighting = true;

    spin m_spin{euler::vec3 <float>{0.7f, 1.1f, 0.45f}};
    float m_zoom = 150.0f;
};

} // namespace

texture_cube_effect::texture_cube_effect() {
    init_palette();
    generate_textures();

    // Build cube with 24 vertices (4 per face) for precise UV mapping
    constexpr float s = 40.0f;
    constexpr float uv_max = 63.0f;

    auto add_face = [this](
        const euler::vec3 <float>& p0, const euler::vec3 <float>& p1,
        const euler::vec3 <float>& p2, const euler::vec3 <float>& p3,
        const euler::vec3 <float>& normal) {
        const int base = static_cast <int>(m_vertices.size());
        m_vertices.push_back({p0, {0.0f, 0.0f}});
        m_vertices.push_back({p1, {uv_max, 0.0f}});
        m_vertices.push_back({p2, {uv_max, uv_max}});
        m_vertices.push_back({p3, {0.0f, uv_max}});

        m_triangles.push_back({base + 0, base + 1, base + 2, normal});
        m_triangles.push_back({base + 0, base + 2, base + 3, normal});
    };

    // Front (+Z)
    add_face({-s, -s,  s}, { s, -s,  s}, { s,  s,  s}, {-s,  s,  s}, { 0,  0,  1});
    // Back (-Z)
    add_face({ s, -s, -s}, {-s, -s, -s}, {-s,  s, -s}, { s,  s, -s}, { 0,  0, -1});
    // Right (+X)
    add_face({ s, -s,  s}, { s, -s, -s}, { s,  s, -s}, { s,  s,  s}, { 1,  0,  0});
    // Left (-X)
    add_face({-s, -s, -s}, {-s, -s,  s}, {-s,  s,  s}, {-s,  s, -s}, {-1,  0,  0});
    // Top (+Y)
    add_face({-s,  s,  s}, { s,  s,  s}, { s,  s, -s}, {-s,  s, -s}, { 0,  1,  0});
    // Bottom (-Y)
    add_face({-s, -s, -s}, { s, -s, -s}, { s, -s,  s}, {-s, -s,  s}, { 0, -1,  0});

    reset();
}

void texture_cube_effect::init_palette() {
    // Palette ramp partitioned into 4 lighting banks of 64 colors
    // Bank 0 (0..63): Gold / Amber Gradient for Texture 0, black at entry 0
    set_palette_curve(canvas(), 0, 63, power_ramp{{290.0f}, {220.0f}, {120.0f, 2.0f}});

    // Bank 1 (64..127): Cyber Cyan Neon Gradient for Texture 1
    set_palette_curve(canvas(), 64, 127, power_ramp{{80.0f, 2.0f}, {215.0f, 1.0f, 40.0f}, {155.0f, 1.0f, 100.0f}});

    // Bank 2 (128..191): Ruby / Magenta Gradient for Texture 2
    set_palette_curve(canvas(), 128, 191, power_ramp{{195.0f, 1.0f, 60.0f}, {90.0f, 2.0f}, {180.0f}});

    // Bank 3 (192..255): Monochrome Chrome Gradient
    set_palette_gradient(canvas(), {{192, {0, 0, 0}}, {255, {255, 255, 255}}});
}

void texture_cube_effect::generate_textures() {
    // ------------------------------------------------------------------------
    // Texture 0: Checkerboard with Gold Bevel Frame
    // ------------------------------------------------------------------------
    shade_pixels(pixel_rows(m_textures[0], tex_size), [](int x, int y) -> std::uint8_t {
        const bool border = (x < 3 || x >= tex_size - 3 || y < 3 || y >= tex_size - 3);
        return border ? 58 : (checker(x, y, 8) ? 48 : 18);
    });

    // ------------------------------------------------------------------------
    // Texture 1: Cyber Grid with Circuit Traces
    // ------------------------------------------------------------------------
    shade_pixels(pixel_rows(m_textures[1], tex_size), [](int x, int y) -> std::uint8_t {
        const bool grid = (x % 16 == 0 || y % 16 == 0);
        const bool center_chip = (x >= 24 && x < 40 && y >= 24 && y < 40);
        std::uint8_t val = 70; // Dark cyber blue
        if (grid) val = 110; // Bright trace
        if (center_chip) val = 125; // Core chip
        return val;
    });

    // ------------------------------------------------------------------------
    // Texture 2: Concentric Target Mandala
    // ------------------------------------------------------------------------
    shade_pixels(pixel_rows(m_textures[2], tex_size), [](int x, int y) -> std::uint8_t {
        const float r = euler::length(euler::vec2 <float>{static_cast <float>(x - 32), static_cast <float>(y - 32)});
        const int ring = static_cast <int>(r / 5.0f) % 2;
        return (ring == 0) ? 180 : 140;
    });
}

void texture_cube_effect::reset() {
    canvas().clear(0);
    m_spin.reset();
    m_zoom = 150.0f;
}

void texture_cube_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::t)) {
        m_texture_idx = cycle(m_texture_idx, num_textures);
    }

    if (in.pressed(neutrino::key::l)) {
        m_enable_lighting = !m_enable_lighting;
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_zoom = euler::clamp(m_zoom + 80.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 60.0f, 300.0f);

    m_spin.steer(held_arrows(in), delta);

    // Quaternion auto-rotation
    m_spin.advance(delta);
}

void texture_cube_effect::draw_textured_triangle(const screen_vertex& c0, const screen_vertex& c1,
                                                 const screen_vertex& c2, float light_intensity,
                                                 const neutrino::canvas_lock <neutrino::image_kind::indexed>& px) {
    const neutrino::render_pos a{c0.position.x, c0.position.y};
    const neutrino::render_pos b{c1.position.x, c1.position.y};
    const neutrino::render_pos c{c2.position.x, c2.position.y};
    const triangle_plane u_plane(a, b, c, c0.uv.x(), c1.uv.x(), c2.uv.x());
    const triangle_plane v_plane(a, b, c, c0.uv.y(), c1.uv.y(), c2.uv.y());

    const std::uint8_t* tex = m_textures[m_texture_idx].data();
    const float light_mult = m_enable_lighting ? light_intensity : 1.0f;

    for_each_triangle_span(a, b, c, neutrino::rect{0, 0, px.width(), px.height()},
                           [&](int y, int x_begin, int x_end) {
        const auto row = px.row(y);
        const float yc = static_cast <float>(y) + 0.5f;
        for (int x = x_begin; x < x_end; ++x) {
            // The texel under the pixel's centre
            const float xc = static_cast <float>(x) + 0.5f;
            const int u = static_cast <int>(u_plane.at(xc, yc)) & 63;
            const int v = static_cast <int>(v_plane.at(xc, yc)) & 63;

            // Lit inside the texel's bank of 64, a darker shade of its own colour; 0 is the background
            const std::uint8_t tex_col = tex[v * tex_size + u];
            const int bank = tex_col & 0xc0;
            const int level = static_cast <int>(static_cast <float>(tex_col & 0x3f) * light_mult);
            row[static_cast <std::size_t>(x)] = static_cast <std::uint8_t>(euler::max(bank + euler::min(level, 63), 1));
        }
    });
}

void texture_cube_effect::draw() {
    canvas().clear(0);

    // The camera 210 from the origin: the cube, within 70 of it, stays in front
    const perspective_params view{.focal = m_zoom, .camera = 210.0f, .min_depth = 10.0f};

    const auto mat = m_spin.orientation().to_matrix3();

    // Transform vertices to screen coordinates
    std::vector <std::optional <screen_vertex>> tv(m_vertices.size());
    for (std::size_t i = 0; i < m_vertices.size(); ++i) {
        if (const std::optional <projected_point> p = perspective(mat * m_vertices[i].pos, view)) {
            tv[i] = screen_vertex{p->position, m_vertices[i].uv};
        }
    }

    // Directional light (top-right-front), of length 0.999
    const blinn_phong_params lambert{.light = {0.577f, 0.577f, 0.577f}, .ambient = 0.35f, .diffuse = 0.65f};

    // Render triangles with backface culling
    WITH_PIXELS(canvas(), px) {
        for (const auto& tri : m_triangles) {
            const std::optional <screen_vertex>& p0 = tv[static_cast <std::size_t>(tri.v0)];
            const std::optional <screen_vertex>& p1 = tv[static_cast <std::size_t>(tri.v1)];
            const std::optional <screen_vertex>& p2 = tv[static_cast <std::size_t>(tri.v2)];
            if (!p0 || !p1 || !p2) {
                continue;
            }

            // Backface culling: 2D screen cross product
            if (!faces_viewer(p0->position, p1->position, p2->position)) continue; // Face points away from viewer

            // Lambertian lighting of the rotated face normal: ambient 0.35 + diffuse 0.65
            const float light_intensity = blinn_phong(mat * tri.normal, lambert);

            draw_textured_triangle(*p0, *p1, *p2, light_intensity, px);
        }
    }
}

std::unique_ptr <effect_base> make_texture_cube() {
    return std::make_unique <texture_cube_effect>();
}

} // namespace demoscene
