#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/spin.hh"
#include "../gallery/themes.hh"
#include "../gallery/view3d.hh"
#include "../raster/pixel_passes.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point3.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/matrix/matrix.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Dot morphing: every shape is the same number of points, and point i of one shape glides
 *        to point i of the next.
 *
 * Five shapes are made as N points each (N from 1024 to 4096): a sphere on a Fibonacci spiral,
 * a torus 64 points round its tube, a cube whose point i lies on face i mod 6 in a Fibonacci
 * lattice inside the face, a double helix of alternating strands, and a trefoil knot. A morph
 * moves each point along P = A_i + (B_i - A_i)·(1 - cos πα)/2, α from 0 to 1, so the dots start
 * and stop slowly; the new shape then holds as long, and the next morph begins. The points are
 * turned by a steady spin and projected from a camera 240 away; a dot's colour is its depth,
 * (280 - z)·2.125 within 20 to 255, and a dot brighter than 220 also sets the pixels right of
 * it and below it to half its colour. Each 60 Hz frame starts cleared, or, with trails, with every colour times
 * 210/256.
 *
 * After: the gallery's own, after the idea of dotmorph.cpp (Johan Gardhage, Demoresearch);
 * not a translation. Space morphs to the next shape, + and - change N by 1024, [ and ] the
 * speed, the arrows steer the spin, W and S zoom, A turns the trails on and off, C changes the
 * colours, R starts again.
 */
class dotmorph_effect final : public canvas_effect {
public:
    dotmorph_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    /// What one frame of the 60 Hz display the effect was made on drew:
    /// the phosphor's decay, or a clear, and the dots.
    void draw_frame();
    retrace_clock m_frames{60};                // that display's frames, a draw_frame() each

    void reset();
    void init_palette();
    /// Each shape as @p count points, its parameter spread over them all.
    void generate_shapes(std::size_t count);

    static constexpr std::size_t max_particles = 4096;
    enum class shape { sphere, torus, cube, helix, trefoil, count };

    /// The points of shape @p s.
    [[nodiscard]] std::vector <euler::point3 <float>>& points(shape s) {
        return m_shapes[static_cast <std::size_t>(s)];
    }

    std::vector <std::vector <euler::point3 <float>>> m_shapes;

    std::size_t m_active_particles = 2048;
    shape m_source_shape = shape::sphere;
    shape m_target_shape = shape::torus;
    float m_morph_progress = 0.0f; // 0.0 -> 2.0 (0..1 morphing, 1..2 holding)
    float m_morph_speed = 1.2f;
    bool m_phosphor_trails = false;

    int m_theme = 0; // 0 cyan, 1 gold, 2 magenta, 3 green
    spin m_spin{euler::vec3 <float>{0.5f, 1.1f, 0.35f}};
    float m_zoom = 150.0f;
};

} // namespace

dotmorph_effect::dotmorph_effect()
    : m_shapes(static_cast <std::size_t>(shape::count), std::vector <euler::point3 <float>>(max_particles))
{
    generate_shapes(m_active_particles);
    reset();
}

void dotmorph_effect::generate_shapes(std::size_t count) {
    constexpr float pi = euler::constants <float>::pi;
    constexpr float pi2 = euler::constants <float>::two_pi;
    const float golden_angle = pi * (3.0f - euler::sqrt(5.0f));
    const float golden_ratio_conjugate = (euler::sqrt(5.0f) - 1.0f) * 0.5f;

    // A sphere: a Fibonacci spiral, a golden angle a point
    constexpr float sphere_radius = 65.0f;
    for (std::size_t i = 0; i < count; ++i) {
        const float y = 1.0f - (static_cast <float>(i) / static_cast <float>(count - 1)) * 2.0f;
        const float radius_at_y = euler::sqrt(euler::max(0.0f, 1.0f - y * y));
        const float theta = golden_angle * static_cast <float>(i);

        const float x = euler::cos(theta) * radius_at_y * sphere_radius;
        const float z = euler::sin(theta) * radius_at_y * sphere_radius;
        points(shape::sphere)[i] = euler::point3 <float>{x, y * sphere_radius, z};
    }

    // A torus: 64 points round the tube, count / 64 round the ring
    constexpr float major_r = 52.0f;
    constexpr float minor_r = 22.0f;
    for (std::size_t i = 0; i < count; ++i) {
        const float u = static_cast <float>(i % 64) / 64.0f * pi2;
        const float v = static_cast <float>(i / 64) / static_cast <float>(count / 64) * pi2;

        const float x = (major_r + minor_r * euler::cos(u)) * euler::cos(v);
        const float y = (major_r + minor_r * euler::cos(u)) * euler::sin(v);
        const float z = minor_r * euler::sin(u);
        points(shape::torus)[i] = euler::point3 <float>{x, y, z};
    }

    // A cube: point i on face i % 6, the face's points a Fibonacci lattice over the face,
    // strictly inside it, so no two points meet, not even on an edge
    constexpr float s = 48.0f;
    for (std::size_t i = 0; i < count; ++i) {
        const int face = static_cast <int>(i % 6);
        const std::size_t on_face = (count - i % 6 + 5) / 6;
        const float k = static_cast <float>(i / 6) + 0.5f;
        const float u = ((k / static_cast <float>(on_face)) * 2.0f - 1.0f) * s;
        const float v = (euler::fract(k * golden_ratio_conjugate) * 2.0f - 1.0f) * s;

        switch (face) {
        case 0: points(shape::cube)[i] = euler::point3 <float>{ s,  u,  v}; break;
        case 1: points(shape::cube)[i] = euler::point3 <float>{-s,  u,  v}; break;
        case 2: points(shape::cube)[i] = euler::point3 <float>{ u,  s,  v}; break;
        case 3: points(shape::cube)[i] = euler::point3 <float>{ u, -s,  v}; break;
        case 4: points(shape::cube)[i] = euler::point3 <float>{ u,  v,  s}; break;
        default:points(shape::cube)[i] = euler::point3 <float>{ u,  v, -s}; break;
        }
    }

    // A double helix: the even points on one strand, the odd on the other, half a turn round
    for (std::size_t i = 0; i < count; ++i) {
        const float t = (static_cast <float>(i) / static_cast <float>(count)) * pi * 8.0f - (pi * 4.0f);
        const float strand = (i % 2 == 0) ? 0.0f : pi;
        constexpr float helix_r = 38.0f;

        const float x = euler::cos(t + strand) * helix_r;
        const float y = (t / (pi * 4.0f)) * 75.0f;
        const float z = euler::sin(t + strand) * helix_r;
        points(shape::helix)[i] = euler::point3 <float>{x, y, z};
    }

    // A trefoil knot
    for (std::size_t i = 0; i < count; ++i) {
        const float t = (static_cast <float>(i) / static_cast <float>(count)) * pi2;
        const float x = (euler::sin(t) + 2.0f * euler::sin(2.0f * t)) * 24.0f;
        const float y = (euler::cos(t) - 2.0f * euler::cos(2.0f * t)) * 24.0f;
        const float z = (-euler::sin(3.0f * t)) * 32.0f;
        points(shape::trefoil)[i] = euler::point3 <float>{x, y, z};
    }
}

void dotmorph_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_source_shape = shape::sphere;
    m_target_shape = shape::torus;
    m_morph_progress = 0.0f;
    m_spin.reset();
    m_zoom = 150.0f;
}

void dotmorph_effect::init_palette() {
    switch (m_theme) {
    case 0: // cyan to white
        set_palette_gradient(canvas(), {{0, {0, 60, 100}}, {153, {40, 220, 255}}, {255, {255, 255, 255}}});
        break;
    case 1: // black through red to gold
        set_palette_curve(canvas(), 0, 255, pale_gold_ramp);
        break;
    case 2: // dark blue through purple to magenta
        set_palette_curve(canvas(), 0, 255, power_ramp{{255.0f}, {80.0f, 2.0f}, {175.0f, 1.0f, 80.0f}});
        break;
    case 3: // dark to pale green
        set_palette_curve(canvas(), 0, 255, power_ramp{{120.0f, 2.0f}, {215.0f, 1.0f, 40.0f}, {60.0f, 2.0f}});
        break;
    }
    canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0));
}

void dotmorph_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_source_shape = m_target_shape;
        m_target_shape = cycle(m_target_shape, shape::count);
        m_morph_progress = 0.0f;
    }

    const std::size_t particles = m_active_particles;
    if (in.pressed(neutrino::key::equals) || in.pressed(neutrino::key::kp_plus)) {
        m_active_particles = euler::min(max_particles, m_active_particles + 1024);
    }
    if (in.pressed(neutrino::key::minus) || in.pressed(neutrino::key::kp_minus)) {
        m_active_particles = euler::max(std::size_t{1024}, m_active_particles - 1024);
    }
    if (m_active_particles != particles) {
        generate_shapes(m_active_particles);
    }

    if (in.pressed(neutrino::key::rightbracket)) {
        m_morph_speed = euler::min(3.0f, m_morph_speed + 0.3f);
    }
    if (in.pressed(neutrino::key::leftbracket)) {
        m_morph_speed = euler::max(0.4f, m_morph_speed - 0.3f);
    }

    if (in.pressed(neutrino::key::a)) {
        m_phosphor_trails = !m_phosphor_trails;
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, 4);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_zoom = euler::clamp(m_zoom + 80.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 60.0f, 300.0f);

    m_spin.steer(held_arrows(in), delta);

    // The morph while the progress runs 0 to 1, the shape held from 1 to 2, then the next
    m_morph_progress += delta * m_morph_speed;
    if (m_morph_progress >= 2.0f) {
        m_source_shape = m_target_shape;
        m_target_shape = cycle(m_target_shape, shape::count);
        m_morph_progress = 0.0f;
    }

    m_spin.advance(delta);

    for (int i = m_frames.advance(neutrino::sim_duration(delta)); i > 0; --i) {
        draw_frame();
    }
}

void dotmorph_effect::draw_frame() {
    if (m_phosphor_trails) {
        static constexpr index_table decayed = attenuate_table(210, 256);
        WITH_PIXELS(canvas(), pixels) {
            remap_indices(pixels, decayed);
        }
    } else {
        canvas().clear(0);
    }

    // The camera 240 from the shapes' centre, and the dots nearer than 10 left out
    const perspective_params view{.focal = m_zoom, .camera = 240.0f, .min_depth = 10.0f};

    const auto mat = m_spin.orientation().to_matrix3();

    const bool is_morphing = (m_morph_progress < 1.0f);
    const float alpha_clamped = euler::saturate(m_morph_progress);
    const float smooth_alpha = 0.5f * (1.0f - euler::cos(alpha_clamped * euler::constants <float>::pi));

    const auto* src = points(m_source_shape).data();
    const auto* dst = points(m_target_shape).data();
    const std::size_t total_pts = m_active_particles;

    // A dot, 1, and a glowing one with half its colour to the right and below, 2
    static constexpr std::array <std::uint8_t, 1> dot_weights{1};
    static constexpr std::array <std::uint8_t, 4> glowing_dot_weights{1, 2, 2, 0};
    const footprint dot{1, 1, {0, 0}, dot_weights};
    const footprint glowing_dot{2, 2, {0, 0}, glowing_dot_weights};

    WITH_PIXELS(canvas(), pixels) {
        for (std::size_t i = 0; i < total_pts; ++i) {
            const euler::point3 <float> p = is_morphing ? euler::lerp(src[i], dst[i], smooth_alpha) : src[i];
            const euler::vec3 <float> rotated = mat * p.vec();
            const std::optional <projected_point> projected = perspective(rotated, view);
            if (!projected) continue;

            const euler::point2 <int> at = euler::floor(projected->position);
            const float pz = rotated.z() + view.camera;

            // The palette spans the depths from 280 (entry 0) to 160 (255), about the nearest any
            // shape's dots come, so the nearest dots pass 220 and glow
            const int depth_col = static_cast <int>((280.0f - pz) * 2.125f);
            const std::uint8_t col = static_cast <std::uint8_t>(euler::clamp(depth_col, 20, 255));

            stamp(pixels, {at.x, at.y}, col > 220 ? glowing_dot : dot, [col](std::uint8_t, std::uint8_t weight) {
                return weight == 1 ? col : static_cast <std::uint8_t>(col / 2);
            });
        }
    }
}

void dotmorph_effect::draw() {

}

namespace {
const registration card{{
    .number = 33,
    .name = "3D Particle Morphing",
    .summary = "Points morphing between 3D shapes",
    .original_file = "the gallery's own, after dotmorph.cpp (1990s Demoresearch)",
    .author = "the gallery, after Johan Gardhage",
    .math_formula = "P_i(t) = (1 - alpha(t))·A_i + alpha(t)·B_i; alpha(t) = 1/2(1 - cos(pi·t))",
    .description = "Points gliding from shape to shape: a sphere, a torus, a cube, a double helix and a trefoil "
                   "knot.",
    .controls_hint = "Space: Morph Next | +/-: Points (1k..4k) | [/]: Speed | Arrows: Rotate | W/S: Zoom | A: "
                     "Phosphor Trails | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <dotmorph_effect>();
    }}};
} // namespace

} // namespace demoscene
