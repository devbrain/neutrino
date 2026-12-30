#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"

#include <neutrino/coordinates.hh>
#include <neutrino/video/canvas/canvas.hh>

#include <array>
#include <vector>
#include <euler/angles/radian.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/quaternion/quaternion_ops.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>
#include <algorithm>
#include <cmath>
#include <memory>
#include <euler/math/basic.hh>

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
        size_t v0, v1, v2, v3;
        bool is_white;
        float depth = 0.0f;
    };

    void init_palette();
    void build_mesh();

    static constexpr int grid_size = 7; // 7x7 vertices = 6x6 = 36 quad tiles
    static constexpr int vertex_count = grid_size * grid_size;

    std::vector<euler::vec3<float>> m_base_vertices;
    std::vector<quad_face> m_faces;

    euler::quaternion<float> m_orientation;
    euler::vec3<float> m_angular_velocity{0.6f, 0.9f, 0.4f};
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
    constexpr float half_span = (static_cast<float>(grid_size - 1) * step) * 0.5f;

    // Generate 7x7 vertex grid in the XY plane
    for (int j = 0; j < grid_size; ++j) {
        for (int i = 0; i < grid_size; ++i) {
            const float x = static_cast<float>(i) * step - half_span;
            const float y = static_cast<float>(j) * step - half_span;
            m_base_vertices.push_back(euler::vec3<float>{x, y, 0.0f});
        }
    }

    // Generate 6x6 = 36 quad faces with alternating checkerboard pattern
    for (int j = 0; j < grid_size - 1; ++j) {
        for (int i = 0; i < grid_size - 1; ++i) {
            const size_t v0 = static_cast<size_t>(j * grid_size + i);
            const size_t v1 = static_cast<size_t>(j * grid_size + (i + 1));
            const size_t v2 = static_cast<size_t>((j + 1) * grid_size + (i + 1));
            const size_t v3 = static_cast<size_t>((j + 1) * grid_size + i);

            const bool is_white = !checker(i, j);
            m_faces.push_back({v0, v1, v2, v3, is_white, 0.0f});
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
    m_orientation = euler::quaternion<float>::identity();
    m_angular_velocity = euler::vec3<float>{0.6f, 0.9f, 0.4f};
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
    m_angular_velocity[1] = euler::clamp(
        m_angular_velocity[1] + 2.0f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), -8.0f, 8.0f);
    m_angular_velocity[0] = euler::clamp(
        m_angular_velocity[0] + 2.0f * delta * held_axis(in, neutrino::key::up, neutrino::key::down), -8.0f, 8.0f);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // Increment 3D rotation using euler::quaternion
    const float speed = m_angular_velocity.length();
    if (speed > 1e-4f) {
        const euler::vec3<float> axis = m_angular_velocity.normalized();
        const euler::radian<float> angle_delta = euler::radian<float>(speed * delta);
        const euler::quaternion<float> delta_rot = euler::quaternion<float>::from_axis_angle(axis, angle_delta);
        m_orientation = (delta_rot * m_orientation).normalized();
    }
}

void checkerboard3d_effect::draw() {
    canvas().clear(0);

    constexpr float camera_z = 180.0f;
    const euler::vec3<float> light_dir = euler::vec3<float>{0.4f, 0.7f, -1.0f}.normalized();

    // 1. Calculate dynamic wave deformation & rotate vertices
    std::vector<euler::vec3<float>> rotated_vertices;
    rotated_vertices.reserve(vertex_count);

    std::vector<neutrino::render_pos> screen_pos(vertex_count);

    for (size_t idx = 0; idx < m_base_vertices.size(); ++idx) {
        const auto& base = m_base_vertices[idx];

        // Wave deformation
        float z_disp = 0.0f;
        if (m_wave_mode == 1) {
            z_disp = 16.0f * std::sin(base.x() * 0.07f + time() * 3.2f) * std::cos(base.y() * 0.07f + time() * 2.4f);
        } else if (m_wave_mode == 2) {
            z_disp = 12.0f * std::sin((base.x() * base.y()) * 0.002f + time() * 2.8f);
        }

        const euler::vec3<float> local_pos{base.x(), base.y(), z_disp};
        const euler::vec3<float> rot_pos = m_orientation.rotate(local_pos);
        rotated_vertices.push_back(rot_pos);

        // Perspective projection
        const float pz = rot_pos.z() + camera_z;
        const float inv_z = (pz > 1.0f) ? (m_zoom / pz) : 1.0f;

        screen_pos[idx] = neutrino::render_pos{160.0f + rot_pos.x() * inv_z, 100.0f + rot_pos.y() * inv_z};
    }

    // 2. Compute face depth for Painter's Algorithm sorting
    for (auto& face : m_faces) {
        face.depth = (rotated_vertices[face.v0].z() +
                      rotated_vertices[face.v1].z() +
                      rotated_vertices[face.v2].z() +
                      rotated_vertices[face.v3].z()) * 0.25f;
    }

    // Sort faces from back to front (largest depth first)
    std::vector<size_t> sorted_indices(m_faces.size());
    for (size_t i = 0; i < sorted_indices.size(); ++i) sorted_indices[i] = i;

    std::sort(sorted_indices.begin(), sorted_indices.end(), [&](size_t a, size_t b) {
        return m_faces[a].depth > m_faces[b].depth;
    });

    // 3. Rasterize faces with two-sided Lambertian diffuse shading
    for (size_t face_idx : sorted_indices) {
        const auto& face = m_faces[face_idx];

        const auto& p0 = rotated_vertices[face.v0];
        const auto& p1 = rotated_vertices[face.v1];
        const auto& p2 = rotated_vertices[face.v2];

        // Face normal via cross product
        const euler::vec3<float> e1 = p1 - p0;
        const euler::vec3<float> e2 = p2 - p0;
        const euler::vec3<float> cross_prod = euler::cross(e1, e2);
        const euler::vec3<float> normal = cross_prod.normalized();

        // Two-sided Lambertian diffuse reflection: |N · L|
        const float diffuse = std::abs(euler::dot(normal, light_dir));
        const float intensity = std::clamp(0.20f + 0.80f * diffuse, 0.0f, 1.0f);

        // Color index calculation based on tile type and active theme
        uint8_t color_idx = 0;
        const int shade_offset = static_cast<int>(intensity * 38.0f);

        switch (m_color_theme) {
        case 0:
            color_idx = face.is_white
                ? static_cast<uint8_t>(41 + shade_offset)  // Ivory White
                : static_cast<uint8_t>(1 + shade_offset);   // Dark Slate
            break;
        case 1:
            color_idx = face.is_white
                ? static_cast<uint8_t>(81 + shade_offset)  // Neon Cyan
                : static_cast<uint8_t>(121 + shade_offset); // Hot Magenta
            break;
        case 2:
            color_idx = face.is_white
                ? static_cast<uint8_t>(201 + shade_offset) // Brilliant Gold
                : static_cast<uint8_t>(161 + shade_offset); // Emerald Green
            break;
        default:
            break;
        }

        // Draw the quad as its two triangles: the wave bends it, and seen nearly edge on a bent
        // quad's outline crosses itself
        const std::array<neutrino::render_pos, 3> first{screen_pos[face.v0], screen_pos[face.v1], screen_pos[face.v2]};
        const std::array<neutrino::render_pos, 3> second{screen_pos[face.v0], screen_pos[face.v2], screen_pos[face.v3]};
        canvas().fill_polygon(first, color_idx);
        canvas().fill_polygon(second, color_idx);
    }
}

namespace {
const registration card{{
    .number = 13,
    .name = "3D Checkerboard Plane",
    .original_file = "3DCHKBRD.PAS (1994)",
    .author = "Bas van Gaalen & Sean Palmer",
    .math_formula = "v' = q · (u, v, z) · q⁻¹; z = A · sin(ω₁u + t) · cos(ω₂v + t)",
    .description = "Tumbling 3D checkerboard surface with dynamic undulating ripples and diffuse lighting.",
    .controls_hint = "Arrows: Rotate | W/S: Zoom | Space: Wave Mode | C: Color Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<checkerboard3d_effect>();
    }}};
} // namespace

} // namespace demoscene
