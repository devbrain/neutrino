#include "glass.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/spin.hh"
#include "../../gallery/themes.hh"
#include "../../gallery/view3d.hh"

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
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Glass by adding: each face adds its tint to the palette index of every pixel it covers,
 *        saturating at 255, so where faces overlap the glass grows brighter.
 *
 * The palette is a gradient from a dark tint through the tint to white at 255, and entry 0 is the
 * background. Each frame the corners are turned by the spin's quaternion and projected in
 * perspective, the camera 220 from the origin. Each face is lit by 0.25·|n·l| + 0.75·(1 - |n_z|):
 * diffuse light from either side, and a term that brightens a face seen edge-on. Its tint,
 * 45 + 45 times that, is added to each pixel of its spans. A saturating add gives the same sum in
 * any order, so the faces are neither sorted nor culled.
 *
 * After: the gallery's own, after the idea of 3D_TRANS.PAS and 3D_HOLE.PAS (Bas van Gaalen), its
 * ring 3D_HOLE.PAS's shape; not a translation. Unlike the glenz card's polyhedra it lights each
 * face and draws no borders. The arrows steer the spin, W and S zoom, P changes the shape (cube,
 * octahedron, ring), C the tint (cyan, magenta, amber) and R resets.
 */
class trans_glass3d_effect final : public canvas_effect {
public:
    trans_glass3d_effect();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "I(x, y) = min(255, I + I_poly); v' = q · v · q⁻¹";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: additive translucent glass polyhedra, their faces lit and brighter "
               "edge-on.";
    }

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

    int m_shape_mode = 0;   // 0 = cube, 1 = octahedron, 2 = hexagonal ring
    int m_tint_theme = 0;   // 0 = cyan, 1 = magenta, 2 = amber
};

// The three tints, each a gradient from entry 0, which then becomes the background.
// Dark teal to cyan to white
constexpr neutrino::palette_stop emerald_cyan_glass[] = {
    {0, {0, 40, 60}}, {152, {30, 214, 234}}, {153, {30, 215, 255}}, {255, {255, 255, 255}}
};
// Dark violet to magenta to white
constexpr neutrino::palette_stop amethyst_ruby_glass[] = {
    {0, {60, 0, 50}}, {152, {234, 30, 169}}, {153, {255, 30, 170}}, {255, {255, 255, 255}}
};
// Dark brown to amber to white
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
        // A cube: 8 corners, 12 triangles
        constexpr float s = 45.0f;
        m_vertices = {
            {-s, -s, -s}, { s, -s, -s}, { s,  s, -s}, {-s,  s, -s},
            {-s, -s,  s}, { s, -s,  s}, { s,  s,  s}, {-s,  s,  s}
        };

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
        // An octahedron: 6 corners, 8 triangles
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
        // 3D_HOLE.PAS's hexagonal ring: 12 corners, 16 triangles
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
    canvas().set_palette_color(0, neutrino::color(6, 8, 16)); // the background, near black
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
    if (in.pressed(neutrino::key::p)) {
        m_shape_mode = cycle(m_shape_mode, 3);
        build_shape(m_shape_mode);
    }

    if (in.pressed(neutrino::key::c)) {
        m_tint_theme = cycle(m_tint_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    m_zoom = euler::clamp(m_zoom + 100.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 120.0f, 450.0f);

    m_spin.steer(held_arrows(in), delta);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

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
        // Each pixel gains the tint, up to 255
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

    // The corners turned and projected; one too near the camera has no position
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

    // The faces in any order: a saturating add does not depend on it
    WITH_PIXELS(canvas(), px) {
        for (const auto& face : m_faces) {
            const std::optional <euler::point2 <int>>& s0 = screen_pos[face.v0];
            const std::optional <euler::point2 <int>>& s1 = screen_pos[face.v1];
            const std::optional <euler::point2 <int>>& s2 = screen_pos[face.v2];
            if (!s0 || !s1 || !s2) {
                continue;
            }

            const euler::vec3 <float> normal = face_normal(rotated_v[face.v0], rotated_v[face.v1], rotated_v[face.v2]);

            // Diffuse light from either side, and a term that brightens a face seen edge-on
            const float diffuse = euler::abs(euler::dot(normal, light_dir));
            const float fresnel = 1.0f - euler::abs(normal.z());
            const float intensity = euler::saturate(0.25f * diffuse + 0.75f * fresnel);

            // 45 to 90 a face, so a few faces over each other reach white
            const std::uint8_t tint = static_cast <std::uint8_t>(45.0f + intensity * 45.0f);

            rasterize_glass_triangle(*s0, *s1, *s2, tint, px);
        }
    }
}

std::unique_ptr <effect_base> make_trans_glass3d() {
    return std::make_unique <trans_glass3d_effect>();
}

} // namespace demoscene
