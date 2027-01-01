#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/spin.hh"
#include "../gallery/themes.hh"
#include "../gallery/view3d.hh"
#include "../raster/pixel_passes.hh"
#include "../screen/display.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/coordinates/point2.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own, not a port: a reconstruction of Bas van Gaalen's 3D Dot Matrix Fields (DOTS1.PAS /
 *        DOTS2.PAS).
 *
 * Demonstrates:
 * - 800+ particle mathematical vector field evaluated with multi-harmonic sine waves.
 * - Multi-axis quaternion 3D rotation via euler::quaternion<float>.
 * - Depth-cued 1/z perspective scaling and color gradient mapping.
 * - Simulated phosphor persistence and ghost particle trails.
 */
class dots_wave_effect final : public canvas_effect {
public:
    dots_wave_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    /// What one frame of the 60 Hz display the effect was made on drew:
    /// the phosphor's decay and the dots.
    void draw_frame();
    retrace_clock m_frames{60};                // that display's frames, a draw_frame() each

    void reset();
    void init_palette();
    [[nodiscard]] euler::vec3 <float> compute_dot_position(int index, float t) const;

    static constexpr int num_dots = 850;
    static constexpr int grid_dots = 9 * 9 * 9;   // the cube grid's points

    spin m_spin{euler::vec3 <float>{0.4f, 0.7f, 0.2f}};
    float m_zoom = 220.0f;

    int m_pattern_mode = 0;   // 0 = Undulating Ribbon Wave, 1 = Rotating Torus Ring, 2 = 3D Cube Matrix Grid
    int m_color_theme = 0;    // 0 = Cyan/Ice Blue, 1 = Synthwave Magenta/Purple, 2 = Emerald Green
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// Ice Cyan / Electric Blue
constexpr neutrino::palette_stop ice_cyan[] = {{0, {0, 30, 60}}, {153, {20, 200, 255}}, {255, {255, 255, 255}}};
// Synthwave Hot Pink / Magenta: red jumps to 255 at entry 153
constexpr neutrino::palette_stop synthwave_pink[] = {
    {0, {50, 0, 60}}, {152, {239, 20, 199}}, {153, {255, 20, 200}}, {255, {255, 255, 255}}};
// Matrix Emerald Green: green jumps to 255 at entry 153
constexpr neutrino::palette_stop matrix_emerald[] = {
    {0, {0, 40, 0}}, {152, {30, 239, 40}}, {153, {30, 255, 40}}, {255, {255, 255, 255}}};

constexpr std::array <palette_theme, 3> themes{ice_cyan, synthwave_pink, matrix_emerald};

} // namespace

dots_wave_effect::dots_wave_effect() {
    reset();
}

void dots_wave_effect::init_palette() {
    set_palette_gradient(canvas(), themes[m_color_theme]);
    canvas().set_palette_color(0, neutrino::color(6, 8, 16)); // Deep space background
}

void dots_wave_effect::reset() {
    m_color_theme = 0;
    init_palette();
    canvas().clear(0);
    m_spin.reset();
    m_zoom = 220.0f;
    reset_time();
    m_pattern_mode = 0;
}

euler::vec3 <float> dots_wave_effect::compute_dot_position(int index, float t) const {
    switch (m_pattern_mode) {
    case 0: {
        // Undulating Multi-Harmonic Ribbon Wave (DOTS1.PAS / DOTS2.PAS)
        const float u = static_cast <float>(index) * 0.018f;
        const float x = 85.0f * euler::sin(u * 1.6f + t * 2.2f) + 30.0f * euler::cos(u * 2.8f - t * 1.4f);
        const float y = 60.0f * euler::sin(u * 2.1f - t * 1.8f) + 25.0f * euler::sin(u * 3.5f + t * 2.5f);
        const float z = 60.0f * euler::cos(u * 1.8f + t * 1.6f);
        return euler::vec3 <float>{x, y, z};
    }
    case 1: {
        // Rotating Torus Ring Vortex
        const float u = static_cast <float>(index) * 0.038f;
        const float v = u * 3.0f + t * 2.2f;
        const float r = 55.0f + 22.0f * euler::cos(v);
        const auto ring = euler::point2 <float>::polar(r, euler::radian <float>(u));
        const float z = 25.0f * euler::sin(v);
        return euler::vec3 <float>{ring.x, ring.y, z};
    }
    case 2: {
        // 3D Cube Matrix Grid (9x9x9 = 729 points with spherical wave ripple)
        const int ix = (index % 9) - 4;
        const int iy = ((index / 9) % 9) - 4;
        const int iz = (index / 81) - 4;

        const euler::vec3 <float> d =
            euler::vec3 <float>{static_cast <float>(ix), static_cast <float>(iy), static_cast <float>(iz)} * 14.0f;

        // The point moves along its direction from the centre; the centre itself stays
        const float wave = euler::sin(euler::length(d) * 0.09f - t * 3.5f) * 12.0f;
        return d + euler::normalize(d) * wave;
    }
    default:
        return euler::vec3 <float>{0.0f, 0.0f, 0.0f};
    }
}

void dots_wave_effect::step(float delta, const neutrino::input_snapshot& in) {
    // Switch Pattern
    if (in.pressed(neutrino::key::space)) {
        m_pattern_mode = cycle(m_pattern_mode, 3);
        canvas().clear(0);
    }

    // Switch Color Theme
    if (in.pressed(neutrino::key::c)) {
        m_color_theme = cycle(m_color_theme, static_cast <int>(themes.size()));
        init_palette();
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

    for (int i = m_frames.advance(neutrino::sim_duration(delta)); i > 0; --i) {
        draw_frame();
    }
}

void dots_wave_effect::draw_frame() {
    // The camera 200 from the field's centre
    const perspective_params view{.focal = m_zoom, .camera = 200.0f};

    // 1. Phosphor decay across existing canvas buffer
    static constexpr index_table decayed = decay_table(4);
    WITH_PIXELS(canvas(), px) {
        remap_indices(px, decayed);
    }

    // A dot, 1; a near one with a dimmer neighbour to the right and below as a soft halo, 2
    static constexpr std::array <std::uint8_t, 1> dot_weights{1};
    static constexpr std::array <std::uint8_t, 4> glowing_dot_weights{1, 2, 2, 0};
    const footprint dot{1, 1, {0, 0}, dot_weights};
    const footprint glowing_dot{2, 2, {0, 0}, glowing_dot_weights};

    // 2. Evaluate and plot the dots with depth-cued color and perspective scaling
    const int dots = m_pattern_mode == 2 ? grid_dots : num_dots;
    WITH_PIXELS(canvas(), px) {
        for (int i = 0; i < dots; ++i) {
            const euler::vec3 <float> local_pos = compute_dot_position(i, time());
            const euler::vec3 <float> rot_pos = m_spin.orientation().rotate(local_pos);

            const std::optional <projected_point> projected = perspective(rot_pos, view);
            if (!projected) continue;
            const euler::point2 <int> at = euler::floor(projected->position);
            const float pz = rot_pos.z() + view.camera;

            // Depth cueing: Closer dots (smaller z) are brighter and larger
            const int color_val = euler::clamp(static_cast <int>(180.0f - 1.1f * rot_pos.z()), 40, 255);
            const std::uint8_t color_idx = static_cast <std::uint8_t>(color_val);

            // Near plane magnification
            stamp(px, {at.x, at.y}, pz < 170.0f ? glowing_dot : dot, [color_idx](std::uint8_t, std::uint8_t weight) {
                return weight == 1 ? color_idx : static_cast <std::uint8_t>(color_idx * 0.75f);
            });
        }
    }
}

void dots_wave_effect::draw() {

}

namespace {
const registration card{{
    .number = 16,
    .name = "Sine Wave Dot Matrix",
    .summary = "A 3D grid of dots waving",
    .original_file = "DOTS1.PAS & DOTS2.PAS (1994)",
    .author = "Bas van Gaalen",
    .math_formula = "P_i(t) = q · (x(i,t), y(i,t), z(i,t)) · q⁻¹; x,y,z = Σ A_k · sin(ω_k i ± t)",
    .description = "Classic 3D undulating vector dot matrix with multi-harmonic waves and phosphor trails.",
    .controls_hint = "Arrows: Rotate | W/S: Zoom | Space: Pattern (Ribbon, Torus, Cube Matrix) | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <dots_wave_effect>();
    }}};
} // namespace

} // namespace demoscene
