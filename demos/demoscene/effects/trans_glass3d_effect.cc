#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/spin.hh"
#include "../gallery/themes.hh"
#include "../gallery/view3d.hh"

#include <neutrino/coordinates.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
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
 * @brief The gallery's own, not a port: a reconstruction of Bas van Gaalen's 3D Translucent Glass Polyhedra
 *        (3D_TRANS.PAS / 3D_HOLE.PAS).
 *
 * Demonstrates:
 * - Additive translucent polygon rasterization (mem[es:di] += color) simulating tinted glass.
 * - Multi-axis quaternion orientation tracking via euler::quaternion<float>.
 * - Faces in any order, since a saturating add does not depend on it; normals via euler::cross().
 * - Specular edge highlights and glowing internal refraction layers.
 */
class trans_glass3d_effect final : public canvas_effect {
public:
    trans_glass3d_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    struct glass_face {
        std::size_t v0, v1, v2;
    };

    void init_palette();
    void build_shape(int shape_idx);
    void rasterize_glass_triangle(euler::point2 <int> c0, euler::point2 <int> c1, euler::point2 <int> c2,
                                  std::uint8_t tint_val,
                                  const neutrino::canvas_lock <neutrino::image_kind::indexed>& px);

    std::vector <euler::vec3 <float>> m_vertices;
    std::vector <glass_face> m_faces;

    spin m_spin{euler::vec3 <float>{0.5f, 0.8f, 0.3f}};
    float m_zoom = 240.0f;

    int m_shape_mode = 0;   // 0 = Glass Cube, 1 = Diamond Octahedron, 2 = Hollow Hex Torus
    int m_tint_theme = 0;   // 0 = Emerald Cyan Glass, 1 = Amethyst Ruby Glass, 2 = Amber Sun Glass
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// Emerald Cyan Glass:
// Deep teal -> Vivid cyan -> Incandescent ice white
constexpr neutrino::palette_stop emerald_cyan_glass[] = {
    {0, {0, 40, 60}}, {152, {30, 214, 234}}, {153, {30, 215, 255}}, {255, {255, 255, 255}}
};
// Amethyst Ruby Glass:
// Deep violet -> Vibrant ruby magenta -> Blinding pink-white
constexpr neutrino::palette_stop amethyst_ruby_glass[] = {
    {0, {60, 0, 50}}, {152, {234, 30, 169}}, {153, {255, 30, 170}}, {255, {255, 255, 255}}
};
// Amber Sun Glass:
// Deep mahogany -> Rich golden amber -> Solar white
constexpr neutrino::palette_stop amber_sun_glass[] = {
    {0, {70, 20, 0}}, {152, {244, 169, 20}}, {153, {255, 170, 20}}, {255, {255, 255, 255}}
};

constexpr std::array <palette_theme, 3> themes{emerald_cyan_glass, amethyst_ruby_glass, amber_sun_glass};

} // namespace

trans_glass3d_effect::trans_glass3d_effect() {
    build_shape(0);
    reset();
}

void trans_glass3d_effect::build_shape(int shape_idx) {
    m_vertices.clear();
    m_faces.clear();

    switch (shape_idx) {
    case 0: {
        // Glass Cube (8 vertices, 6 quads = 12 triangles)
        constexpr float s = 45.0f;
        m_vertices = {
            {-s, -s, -s}, { s, -s, -s}, { s,  s, -s}, {-s,  s, -s},
            {-s, -s,  s}, { s, -s,  s}, { s,  s,  s}, {-s,  s,  s}
        };

        // 12 triangles
        const std::array <std::array <std::size_t, 3>, 12> tris = {{
            {0, 1, 2}, {0, 2, 3}, // Back
            {5, 4, 7}, {5, 7, 6}, // Front
            {4, 0, 3}, {4, 3, 7}, // Left
            {1, 5, 6}, {1, 6, 2}, // Right
            {3, 2, 6}, {3, 6, 7}, // Top
            {4, 5, 1}, {4, 1, 0}  // Bottom
        }};
        for (const auto& t : tris) {
            m_faces.push_back({t[0], t[1], t[2]});
        }
        break;
    }
    case 1: {
        // Diamond Octahedron (6 vertices, 8 triangles)
        constexpr float s = 65.0f;
        m_vertices = {
            { 0, -s,  0}, { s,  0,  0}, { 0,  0,  s},
            {-s,  0,  0}, { 0,  0, -s}, { 0,  s,  0}
        };

        const std::array <std::array <std::size_t, 3>, 8> tris = {{
            {0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 4, 1},
            {5, 2, 1}, {5, 3, 2}, {5, 4, 3}, {5, 1, 4}
        }};
        for (const auto& t : tris) {
            m_faces.push_back({t[0], t[1], t[2]});
        }
        break;
    }
    case 2: {
        // Hollow Hexagonal Torus ring (3D_HOLE.PAS: 12 vertices, 16 triangles)
        m_vertices = {
            {-25, -25,  35}, { 25, -25,  35}, { 50, -50,   0}, { 25, -25, -35},
            {-25, -25, -35}, {-50, -50,   0}, {-25,  25,  35}, { 25,  25,  35},
            { 50,  50,   0}, { 25,  25, -35}, {-25,  25, -35}, {-50,  50,   0}
        };

        const std::array <std::array <std::size_t, 3>, 16> tris = {{
            {0, 1, 7}, {0, 7, 6}, {1, 2, 8}, {1, 8, 7},
            {2, 3, 9}, {2, 9, 8}, {3, 4, 10}, {3, 10, 9},
            {4, 5, 11}, {4, 11, 10}, {5, 0, 6}, {5, 6, 11},
            {0, 1, 2}, {2, 3, 4}, {6, 7, 8}, {8, 9, 10}
        }};
        for (const auto& t : tris) {
            m_faces.push_back({t[0], t[1], t[2]});
        }
        break;
    }
    default:
        break;
    }
}

void trans_glass3d_effect::init_palette() {
    set_palette_gradient(canvas(), themes[m_tint_theme]);
    canvas().set_palette_color(0, neutrino::color(6, 8, 16)); // Dark space background
}

void trans_glass3d_effect::reset() {
    m_spin.reset();
    m_zoom = 240.0f;
    m_shape_mode = 0;
    m_tint_theme = 0;
    reset_time();
    init_palette();
    build_shape(0);
}

void trans_glass3d_effect::step(float delta, const neutrino::input_snapshot& in) {
    // Switch 3D Glass Geometry
    if (in.pressed(neutrino::key::space)) {
        m_shape_mode = cycle(m_shape_mode, 3);
        build_shape(m_shape_mode);
    }

    // Switch Glass Color Tint Theme
    if (in.pressed(neutrino::key::c)) {
        m_tint_theme = cycle(m_tint_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    // Zoom Controls
    m_zoom = euler::clamp(m_zoom + 100.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 120.0f, 450.0f);

    // Interactive Manual Rotation Bias
    m_spin.steer(held_arrows(in), delta);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // Increment 3D rotation using euler::quaternion
    m_spin.advance(delta);
}

void trans_glass3d_effect::rasterize_glass_triangle(euler::point2 <int> c0, euler::point2 <int> c1,
                                                    euler::point2 <int> c2, std::uint8_t tint_val,
                                                    const neutrino::canvas_lock <neutrino::image_kind::indexed>& px) {
    const auto at = [](euler::point2 <int> c) {
        return neutrino::render_pos{static_cast <float>(c.x), static_cast <float>(c.y)};
    };
    const neutrino::rect clip{0, 0, px.width(), px.height()};
    for_each_triangle_span(at(c0), at(c1), at(c2), clip, [&px, tint_val](int y, int x_begin, int x_end) {
        // Additive translucent blending: mem[es:di] += tint_val
        const auto row = px.row(y);
        for (int x = x_begin; x < x_end; ++x) {
            row[static_cast <std::size_t>(x)] = saturating_add(row[static_cast <std::size_t>(x)], tint_val);
        }
    });
}

void trans_glass3d_effect::draw() {
    canvas().clear(0);

    // The camera 220 from the origin: the shapes, within 80 of it, stay in front
    const perspective_params view{.focal = m_zoom, .camera = 220.0f};
    const euler::vec3 <float> light_dir = euler::vec3 <float>{0.4f, 0.7f, -1.0f}.normalized();

    // 1. Rotate all vertices with quaternion
    std::vector <euler::vec3 <float>> rotated_v;
    rotated_v.reserve(m_vertices.size());

    std::vector <std::optional <euler::point2 <int>>> screen_pos(m_vertices.size());

    for (std::size_t i = 0; i < m_vertices.size(); ++i) {
        const euler::vec3 <float> rot = m_spin.orientation().rotate(m_vertices[i]);
        rotated_v.push_back(rot);
        if (const std::optional <projected_point> p = perspective(rot, view)) {
            screen_pos[i] = euler::floor(p->position);
        }
    }

    // 2. Rasterize translucent faces with additive glass blending: a saturating add, so no order
    WITH_PIXELS(canvas(), px) {
        for (const auto& face : m_faces) {
            const std::optional <euler::point2 <int>>& s0 = screen_pos[face.v0];
            const std::optional <euler::point2 <int>>& s1 = screen_pos[face.v1];
            const std::optional <euler::point2 <int>>& s2 = screen_pos[face.v2];
            if (!s0 || !s1 || !s2) {
                continue;
            }

            const euler::vec3 <float> normal = face_normal(rotated_v[face.v0], rotated_v[face.v1], rotated_v[face.v2]);

            // Two-sided Fresnel / diffuse reflection for glass
            const float diffuse = euler::abs(euler::dot(normal, light_dir));
            const float fresnel = 1.0f - euler::abs(normal.z()); // Edge brightening (Fresnel effect)
            const float intensity = euler::saturate(0.25f * diffuse + 0.75f * fresnel);

            // Glass tint intensity (45..90 per face) so multiple overlapping faces add to full saturation!
            const std::uint8_t tint = static_cast <std::uint8_t>(45.0f + intensity * 45.0f);

            rasterize_glass_triangle(*s0, *s1, *s2, tint, px);
        }
    }
}

namespace {
const registration card{{
    .number = 15,
    .name = "3D Translucent Glass",
    .original_file = "3D_TRANS.PAS & 3D_HOLE.PAS (1994)",
    .author = "Bas van Gaalen",
    .math_formula = "I(x, y) = min(255, I + I_poly); v' = q · v · q⁻¹",
    .description = "Additive translucent glass polyhedra with glowing edge highlights and specular shine.",
    .controls_hint = "Arrows: Rotate | W/S: Zoom | Space: Shape (Cube, Octahedron, Torus) | C: Tint | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <trans_glass3d_effect>();
    }}};
} // namespace

} // namespace demoscene
