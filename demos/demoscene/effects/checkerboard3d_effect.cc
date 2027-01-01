#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/spin.hh"
#include "../gallery/themes.hh"
#include "../gallery/view3d.hh"

#include <neutrino/coordinates.hh>
#include <neutrino/video/canvas/canvas.hh>

#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own, not a port: a reconstruction of Bas van Gaalen's 3D Rotating Checkerboard (3DCHKBRD.PAS).
 *
 * Demonstrates:
 * - 3D parametric surface mesh (49 vertices, 36 quads, alternating checked tiles).
 * - Multi-axis quaternion rotation eliminating gimbal lock (euler::quaternion<float>).
 * - Dynamic undulating surface wave displacement: z(u, v, t) = A·sin(ku·u + t)·cos(kv·v + t).
 * - Depth sorting (Painter's Algorithm) and Lambertian diffuse lighting with face normals.
 */
class checkerboard3d_effect final : public canvas_effect {
public:
    checkerboard3d_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    struct quad_face {
        std::size_t v0, v1, v2, v3;
        bool is_white;
    };

    void init_palette();
    void build_mesh();

    static constexpr int grid_size = 7; // 7x7 vertices = 6x6 = 36 quad tiles
    static constexpr int vertex_count = grid_size * grid_size;

    std::vector <euler::vec3 <float>> m_base_vertices;
    std::vector <quad_face> m_faces;

    spin m_spin{euler::vec3 <float>{0.6f, 0.9f, 0.4f}};
    float m_zoom = 220.0f;

    int m_wave_mode = 1;     // 0 = Flat Rigid Plane, 1 = Undulating Ripple Wave, 2 = Hyperbolic Twist
    int m_color_theme = 0;   // 0 = Classic Ivory / Slate, 1 = Cyberpunk Cyan/Magenta, 2 = Emerald & Gold
};

} // namespace

checkerboard3d_effect::checkerboard3d_effect() {
    build_mesh();
    reset();
}

void checkerboard3d_effect::build_mesh() {
    m_base_vertices.clear();
    m_faces.clear();

    constexpr float step = 14.0f;
    constexpr float half_span = (static_cast <float>(grid_size - 1) * step) * 0.5f;

    // Generate 7x7 vertex grid in the XY plane
    for (int j = 0; j < grid_size; ++j) {
        for (int i = 0; i < grid_size; ++i) {
            const float x = static_cast <float>(i) * step - half_span;
            const float y = static_cast <float>(j) * step - half_span;
            m_base_vertices.push_back(euler::vec3 <float>{x, y, 0.0f});
        }
    }

    // Generate 6x6 = 36 quad faces with alternating checkerboard pattern
    for (int j = 0; j < grid_size - 1; ++j) {
        for (int i = 0; i < grid_size - 1; ++i) {
            const std::size_t v0 = static_cast <std::size_t>(j * grid_size + i);
            const std::size_t v1 = static_cast <std::size_t>(j * grid_size + (i + 1));
            const std::size_t v2 = static_cast <std::size_t>((j + 1) * grid_size + (i + 1));
            const std::size_t v3 = static_cast <std::size_t>((j + 1) * grid_size + i);

            const bool is_white = !checker(i, j);
            m_faces.push_back({v0, v1, v2, v3, is_white});
        }
    }
}

void checkerboard3d_effect::init_palette() {
    // 1..40: Dark tile ramp (Theme 0), from entry 0, which the backdrop then takes
    set_palette_gradient(canvas(), {{0, {20, 25, 35}}, {40, {60, 70, 90}}});

    // 0: Deep space backdrop
    canvas().set_palette_color(0, neutrino::color(8, 10, 20));

    // 41..80: Light tile ramp (Theme 0: Ivory / Cream)
    set_palette_gradient(canvas(), {{41, {140, 140, 125}}, {80, {255, 255, 235}}});

    // 81..120: Cyberpunk Neon Cyan ramp (Theme 1)
    set_palette_gradient(canvas(), {{81, {0, 120, 160}}, {120, {40, 255, 255}}});

    // 121..160: Cyberpunk Hot Magenta ramp (Theme 1)
    set_palette_gradient(canvas(), {{121, {160, 0, 120}}, {160, {255, 30, 220}}});

    // 161..200: Emerald Green ramp (Theme 2)
    set_palette_gradient(canvas(), {{161, {0, 140, 70}}, {200, {30, 255, 150}}});

    // 201..240: Brilliant Gold ramp (Theme 2)
    set_palette_gradient(canvas(), {{201, {180, 140, 20}}, {240, {255, 240, 60}}});
}

void checkerboard3d_effect::reset() {
    m_spin.reset();
    m_zoom = 220.0f;
    m_wave_mode = 1;
    m_color_theme = 0;
    reset_time();
    init_palette();
}

void checkerboard3d_effect::step(float delta, const neutrino::input_snapshot& in) {
    // Interactive Model Wave Mode
    if (in.pressed(neutrino::key::space)) {
        m_wave_mode = cycle(m_wave_mode, 3);
    }

    // Color Theme Switch
    if (in.pressed(neutrino::key::c)) {
        m_color_theme = cycle(m_color_theme, 3);
    }

    // Zoom Controls
    m_zoom = euler::clamp(m_zoom + 100.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 100.0f, 400.0f);

    // Interactive Manual Rotation Bias
    m_spin.steer(held_arrows(in), delta);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // Increment 3D rotation using euler::quaternion
    m_spin.advance(delta);
}

void checkerboard3d_effect::draw() {
    canvas().clear(0);

    // The camera 180 from the plane's centre: the plane, within 62 of it, stays in front
    const perspective_params view{.focal = m_zoom, .camera = 180.0f};
    const euler::vec3 <float> light_dir = euler::vec3 <float>{0.4f, 0.7f, -1.0f}.normalized();

    // 1. Calculate dynamic wave deformation & rotate vertices
    std::vector <euler::vec3 <float>> rotated_vertices;
    rotated_vertices.reserve(vertex_count);

    std::vector <std::optional <neutrino::render_pos>> screen_pos(vertex_count);

    for (std::size_t idx = 0; idx < m_base_vertices.size(); ++idx) {
        const auto& base = m_base_vertices[idx];

        // Wave deformation
        float z_disp = 0.0f;
        if (m_wave_mode == 1) {
            z_disp = 16.0f * euler::sin(base.x() * 0.07f + time() * 3.2f)
                     * euler::cos(base.y() * 0.07f + time() * 2.4f);
        } else if (m_wave_mode == 2) {
            z_disp = 12.0f * euler::sin((base.x() * base.y()) * 0.002f + time() * 2.8f);
        }

        const euler::vec3 <float> local_pos{base.x(), base.y(), z_disp};
        const euler::vec3 <float> rot_pos = m_spin.orientation().rotate(local_pos);
        rotated_vertices.push_back(rot_pos);

        // Perspective projection
        if (const std::optional <projected_point> p = perspective(rot_pos, view)) {
            screen_pos[idx] = neutrino::render_pos{p->position.x, p->position.y};
        }
    }

    // 2. Compute face depth for Painter's Algorithm sorting
    std::vector <float> depths(m_faces.size());
    for (std::size_t i = 0; i < m_faces.size(); ++i) {
        const quad_face& face = m_faces[i];
        depths[i] = (rotated_vertices[face.v0].z() +
                     rotated_vertices[face.v1].z() +
                     rotated_vertices[face.v2].z() +
                     rotated_vertices[face.v3].z()) * 0.25f;
    }

    // 3. Rasterize faces from back to front (largest depth first) with two-sided Lambertian
    //    diffuse shading
    for (const std::size_t face_idx : back_to_front(depths)) {
        const auto& face = m_faces[face_idx];
        if (!screen_pos[face.v0] || !screen_pos[face.v1] || !screen_pos[face.v2] || !screen_pos[face.v3]) {
            continue;
        }

        const euler::vec3 <float> normal =
            face_normal(rotated_vertices[face.v0], rotated_vertices[face.v1], rotated_vertices[face.v2]);

        // Two-sided Lambertian diffuse reflection: |N · L|
        const float diffuse = euler::abs(euler::dot(normal, light_dir));
        const float intensity = euler::saturate(0.20f + 0.80f * diffuse);

        // Color index calculation based on tile type and active theme
        std::uint8_t color_idx = 0;
        const int shade_offset = static_cast <int>(intensity * 38.0f);

        switch (m_color_theme) {
        case 0:
            color_idx = face.is_white
                ? static_cast <std::uint8_t>(41 + shade_offset)  // Ivory White
                : static_cast <std::uint8_t>(1 + shade_offset);   // Dark Slate
            break;
        case 1:
            color_idx = face.is_white
                ? static_cast <std::uint8_t>(81 + shade_offset)  // Neon Cyan
                : static_cast <std::uint8_t>(121 + shade_offset); // Hot Magenta
            break;
        case 2:
            color_idx = face.is_white
                ? static_cast <std::uint8_t>(201 + shade_offset) // Brilliant Gold
                : static_cast <std::uint8_t>(161 + shade_offset); // Emerald Green
            break;
        default:
            break;
        }

        // Draw the quad as its two triangles: the wave bends it, and seen nearly edge on a bent
        // quad's outline crosses itself
        const neutrino::render_pos c0 = *screen_pos[face.v0];
        const neutrino::render_pos c2 = *screen_pos[face.v2];
        const std::array <neutrino::render_pos, 3> first{c0, *screen_pos[face.v1], c2};
        const std::array <neutrino::render_pos, 3> second{c0, c2, *screen_pos[face.v3]};
        canvas().fill_polygon(first, color_idx);
        canvas().fill_polygon(second, color_idx);
    }
}

namespace {
const registration card{{
    .number = 13,
    .name = "3D Checkerboard Plane",
    .summary = "A checkerboard rippling in 3D",
    .original_file = "3DCHKBRD.PAS (1994)",
    .author = "Bas van Gaalen & Sean Palmer",
    .math_formula = "v' = q · (u, v, z) · q⁻¹; z = A · sin(ω₁u + t) · cos(ω₂v + t)",
    .description = "Tumbling 3D checkerboard surface with dynamic undulating ripples and diffuse lighting.",
    .controls_hint = "Arrows: Rotate | W/S: Zoom | Space: Wave Mode | C: Color Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <checkerboard3d_effect>();
    }}};
} // namespace

} // namespace demoscene
