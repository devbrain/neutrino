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
 * @brief A cube of texture-mapped triangles, each face lit by Lambert's law.
 *
 * The cube has four corners a face, each with its own texture coordinates, so every face shows
 * the whole 64x64 texture; a face is two triangles. A frame turns the corners and projects them
 * in perspective, then skips each triangle whose corners run counterclockwise on the screen, the
 * sign of (x1 - x0)(y2 - y0) - (y1 - y0)(x2 - x0): a back face. A convex solid needs nothing more
 * to hide its far side, so the faces are drawn in any order. A triangle is filled row by row, u
 * and v each a plane through its three corners, read at each pixel's centre: the mapping is
 * affine, linear on the screen. A face's brightness is 0.35 + 0.65·max(0, N·L) of its turned
 * normal. Each texture's indices lie in a bank of 64 palette entries that ramp from dark to
 * bright, so a texel is lit by scaling its place within its bank.
 *
 * After: the gallery's own, after the idea of 3D_TMAP2.PAS (Jeroen Bouwens and Bas van Gaalen)
 * and Johan Gardhage's texturecube.cpp; not a translation. T changes the texture (a checkerboard
 * in a frame, a grid with a square in its middle, rings), L turns the light off and on, the
 * arrows steer the spin, W and S zoom, and R starts over.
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

    // The textures, 64x64 each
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

    // 24 corners, 4 a face, so each face has its own texture coordinates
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
    // Four banks of 64 colours, each a ramp from dark to bright
    // Bank 0 (0..63): gold, for texture 0, black at entry 0
    set_palette_curve(canvas(), 0, 63, power_ramp{{290.0f}, {220.0f}, {120.0f, 2.0f}});

    // Bank 1 (64..127): cyan, for texture 1
    set_palette_curve(canvas(), 64, 127, power_ramp{{80.0f, 2.0f}, {215.0f, 1.0f, 40.0f}, {155.0f, 1.0f, 100.0f}});

    // Bank 2 (128..191): magenta, for texture 2
    set_palette_curve(canvas(), 128, 191, power_ramp{{195.0f, 1.0f, 60.0f}, {90.0f, 2.0f}, {180.0f}});

    // Bank 3 (192..255): black to white, used by no texture
    set_palette_gradient(canvas(), {{192, {0, 0, 0}}, {255, {255, 255, 255}}});
}

void texture_cube_effect::generate_textures() {
    // Texture 0: a checkerboard of 8-pixel squares in a frame 3 pixels wide
    shade_pixels(pixel_rows(m_textures[0], tex_size), [](int x, int y) -> std::uint8_t {
        const bool border = (x < 3 || x >= tex_size - 3 || y < 3 || y >= tex_size - 3);
        return border ? 58 : (checker(x, y, 8) ? 48 : 18);
    });

    // Texture 1: a grid of lines 16 pixels apart, a 16-pixel square in its middle
    shade_pixels(pixel_rows(m_textures[1], tex_size), [](int x, int y) -> std::uint8_t {
        const bool grid = (x % 16 == 0 || y % 16 == 0);
        const bool center_chip = (x >= 24 && x < 40 && y >= 24 && y < 40);
        std::uint8_t val = 70;
        if (grid) val = 110;
        if (center_chip) val = 125;
        return val;
    });

    // Texture 2: rings 5 pixels wide about its middle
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

    // The corners, turned and projected
    std::vector <std::optional <screen_vertex>> tv(m_vertices.size());
    for (std::size_t i = 0; i < m_vertices.size(); ++i) {
        if (const std::optional <projected_point> p = perspective(mat * m_vertices[i].pos, view)) {
            tv[i] = screen_vertex{p->position, m_vertices[i].uv};
        }
    }

    // The light along (1, 1, 1), of length 0.999
    const blinn_phong_params lambert{.light = {0.577f, 0.577f, 0.577f}, .ambient = 0.35f, .diffuse = 0.65f};

    WITH_PIXELS(canvas(), px) {
        for (const auto& tri : m_triangles) {
            const std::optional <screen_vertex>& p0 = tv[static_cast <std::size_t>(tri.v0)];
            const std::optional <screen_vertex>& p1 = tv[static_cast <std::size_t>(tri.v1)];
            const std::optional <screen_vertex>& p2 = tv[static_cast <std::size_t>(tri.v2)];
            if (!p0 || !p1 || !p2) {
                continue;
            }

            // A back face: its corners run counterclockwise on the screen
            if (!faces_viewer(p0->position, p1->position, p2->position)) continue;

            // Lambert's law on the turned normal: 0.35 + 0.65·max(0, N·L)
            const float light_intensity = blinn_phong(mat * tri.normal, lambert);

            draw_textured_triangle(*p0, *p1, *p2, light_intensity, px);
        }
    }
}

std::unique_ptr <effect_base> make_texture_cube() {
    return std::make_unique <texture_cube_effect>();
}

} // namespace demoscene
