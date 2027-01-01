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
 * @brief A checkerboard in 3D: a grid of vertices lifted by a wave, turned, projected, and its
 *        tiles filled farthest first, each shaded by its angle to a light.
 *
 * The board is 7 by 7 vertices 14 apart in a plane, 6 by 6 tiles that alternate light and dark.
 * Each frame every vertex (x, y) is lifted to z = 16·sin(0.07x + 3.2t)·cos(0.07y + 2.4t) for the
 * ripple, z = 12·sin(0.002xy + 2.8t) for ripples along hyperbolas, or left flat; it is turned by
 * an orientation that an angular velocity turns on, and projected with the camera 180 from
 * the board's centre. The tiles are sorted by the mean depth of their four corners and filled
 * from the farthest (the painter's algorithm), each as two triangles, as a bent tile seen edge
 * on would cross itself. A tile's light is 0.2 + 0.8·|N·L|, its normal against the light, from
 * either side, and picks an entry of its colour's 40-entry ramp.
 *
 * After: the gallery's own, after the idea of 3DCHKBRD.PAS (Bas van Gaalen and Sean Palmer); not
 * a translation. Space changes the wave, C the colours, W and S zoom, the arrows steer the turn,
 * R starts again.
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

    enum class surface { flat, ripples, hyperbolic_ripples, count };
    surface m_surface = surface::ripples;
    enum class theme { slate_and_ivory, magenta_and_cyan, emerald_and_gold, count };
    theme m_color_theme = theme::slate_and_ivory;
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

    // The vertices, in the xy plane
    for (int j = 0; j < grid_size; ++j) {
        for (int i = 0; i < grid_size; ++i) {
            const float x = static_cast <float>(i) * step - half_span;
            const float y = static_cast <float>(j) * step - half_span;
            m_base_vertices.push_back(euler::vec3 <float>{x, y, 0.0f});
        }
    }

    // The tiles, light and dark in turn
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
    // 1..40: the slate tiles' ramp, from entry 0, which the backdrop then takes
    set_palette_gradient(canvas(), {{0, {20, 25, 35}}, {40, {60, 70, 90}}});

    // 0: the backdrop, a blue near black
    canvas().set_palette_color(0, neutrino::color(8, 10, 20));

    // 41..80: ivory
    set_palette_gradient(canvas(), {{41, {140, 140, 125}}, {80, {255, 255, 235}}});

    // 81..120: cyan
    set_palette_gradient(canvas(), {{81, {0, 120, 160}}, {120, {40, 255, 255}}});

    // 121..160: magenta
    set_palette_gradient(canvas(), {{121, {160, 0, 120}}, {160, {255, 30, 220}}});

    // 161..200: emerald
    set_palette_gradient(canvas(), {{161, {0, 140, 70}}, {200, {30, 255, 150}}});

    // 201..240: gold
    set_palette_gradient(canvas(), {{201, {180, 140, 20}}, {240, {255, 240, 60}}});
}

void checkerboard3d_effect::reset() {
    m_spin.reset();
    m_zoom = 220.0f;
    m_surface = surface::ripples;
    m_color_theme = theme::slate_and_ivory;
    reset_time();
    init_palette();
}

void checkerboard3d_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_surface = cycle(m_surface, surface::count);
    }

    if (in.pressed(neutrino::key::c)) {
        m_color_theme = cycle(m_color_theme, theme::count);
    }

    m_zoom = euler::clamp(m_zoom + 100.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 100.0f, 400.0f);

    m_spin.steer(held_arrows(in), delta);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_spin.advance(delta);
}

void checkerboard3d_effect::draw() {
    canvas().clear(0);

    // The camera 180 from the plane's centre: the plane, within 62 of it, stays in front
    const perspective_params view{.focal = m_zoom, .camera = 180.0f};
    const euler::vec3 <float> light_dir = euler::vec3 <float>{0.4f, 0.7f, -1.0f}.normalized();

    // Each vertex lifted by the wave, turned and projected
    std::vector <euler::vec3 <float>> rotated_vertices;
    rotated_vertices.reserve(vertex_count);

    std::vector <std::optional <neutrino::render_pos>> screen_pos(vertex_count);

    for (std::size_t idx = 0; idx < m_base_vertices.size(); ++idx) {
        const auto& base = m_base_vertices[idx];

        float z_disp = 0.0f;
        if (m_surface == surface::ripples) {
            z_disp = 16.0f * euler::sin(base.x() * 0.07f + time() * 3.2f)
                     * euler::cos(base.y() * 0.07f + time() * 2.4f);
        } else if (m_surface == surface::hyperbolic_ripples) {
            z_disp = 12.0f * euler::sin((base.x() * base.y()) * 0.002f + time() * 2.8f);
        }

        const euler::vec3 <float> local_pos{base.x(), base.y(), z_disp};
        const euler::vec3 <float> rot_pos = m_spin.orientation().rotate(local_pos);
        rotated_vertices.push_back(rot_pos);

        if (const std::optional <projected_point> p = perspective(rot_pos, view)) {
            screen_pos[idx] = neutrino::render_pos{p->position.x, p->position.y};
        }
    }

    // Each tile's depth: the mean of its corners'
    std::vector <float> depths(m_faces.size());
    for (std::size_t i = 0; i < m_faces.size(); ++i) {
        const quad_face& face = m_faces[i];
        depths[i] = (rotated_vertices[face.v0].z() +
                     rotated_vertices[face.v1].z() +
                     rotated_vertices[face.v2].z() +
                     rotated_vertices[face.v3].z()) * 0.25f;
    }

    // The tiles from the farthest (largest depth) to the nearest
    for (const std::size_t face_idx : back_to_front(depths)) {
        const auto& face = m_faces[face_idx];
        if (!screen_pos[face.v0] || !screen_pos[face.v1] || !screen_pos[face.v2] || !screen_pos[face.v3]) {
            continue;
        }

        const euler::vec3 <float> normal =
            face_normal(rotated_vertices[face.v0], rotated_vertices[face.v1], rotated_vertices[face.v2]);

        // Lit from either side: |N · L|
        const float diffuse = euler::abs(euler::dot(normal, light_dir));
        const float intensity = euler::saturate(0.20f + 0.80f * diffuse);

        std::uint8_t color_idx = 0;
        const int shade_offset = static_cast <int>(intensity * 38.0f);

        switch (m_color_theme) {
        case theme::slate_and_ivory:
            color_idx = face.is_white
                ? static_cast <std::uint8_t>(41 + shade_offset)  // ivory
                : static_cast <std::uint8_t>(1 + shade_offset);   // slate
            break;
        case theme::magenta_and_cyan:
            color_idx = face.is_white
                ? static_cast <std::uint8_t>(81 + shade_offset)  // cyan
                : static_cast <std::uint8_t>(121 + shade_offset); // magenta
            break;
        case theme::emerald_and_gold:
            color_idx = face.is_white
                ? static_cast <std::uint8_t>(201 + shade_offset) // gold
                : static_cast <std::uint8_t>(161 + shade_offset); // emerald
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
    .original_file = "the gallery's own, after 3DCHKBRD.PAS (1994)",
    .author = "the gallery, after Bas van Gaalen & Sean Palmer",
    .math_formula = "v' = q · (x, y, z) · q⁻¹; z = 16·sin(0.07x + 3.2t)·cos(0.07y + 2.4t), or 12·sin(0.002xy + 2.8t)",
    .description = "A checkerboard lifted by a wave, tumbling in 3D, each tile shaded by its angle to a light.",
    .controls_hint = "Arrows: Rotate | W/S: Zoom | Space: Wave Mode | C: Color Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <checkerboard3d_effect>();
    }}};
} // namespace

} // namespace demoscene
