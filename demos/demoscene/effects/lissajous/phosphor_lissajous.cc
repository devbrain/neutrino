#include "lissajous.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/spin.hh"
#include "../../gallery/themes.hh"
#include "../../gallery/view3d.hh"
#include "../../raster/pixel_passes.hh"
#include "../../screen/display.hh"
#include "../../screen/retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Dots along a 3D curve, drawn over a screen that fades a little each frame, so the
 *        moving dots leave trails.
 *
 * Sixty times a second every pixel's entry drops by the decay, 1 to 8, which over a palette that
 * runs from the background to white dims it; then 160 points of the curve, t from the clock on in
 * steps of 0.007, are turned by the spin, projected with the camera 200 away, and each drawn as a
 * disc of radius 1 in entry 230 with its centre in 255. The clock runs at 1.5 a second. The curves
 * are a trefoil knot, a 3:4:5 Lissajous curve, a (3, 5) torus knot and a figure eight, each a sum
 * of whole multiples of t, so the clock wraps at 2π.
 *
 * After: the gallery's own, after the idea of FADEPLOT.PAS (Bas van Gaalen); not a translation.
 * Left and Right steer the spin, Up and Down make the trails longer and shorter, W and S zoom, K
 * changes the curve, C the colours, and R resets.
 */
class phosphor_lissajous final : public canvas_effect {
public:
    phosphor_lissajous();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x(t)=Ax·sin(ωx·t+φ); y(t)=Ay·sin(ωy·t); z(t)=Az·cos(ωz·t); P(t) ← P(t) - decay";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own phosphor knots: 3D curves and knots of dots over a fading screen, after FADEPLOT.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    /// What one frame of the 60 Hz display the effect was made on drew:
    /// the decay and the curve's dots.
    void draw_frame();
    retrace_clock m_frames{60};                // that display's frames, a draw_frame() each

    void reset();
    void init_palette();
    [[nodiscard]] euler::vec3 <float> evaluate_curve(float t) const;

    spin m_spin{euler::vec3 <float>{0.4f, 0.7f, 0.2f}};
    float m_zoom = 220.0f;
    float m_time = 0.0f;

    int m_curve_mode = 0;    // 0 = Trefoil Knot, 1 = 3:4:5 Lissajous Ribbon, 2 = Torus Knot, 3 = Figure-8
    int m_phosphor_theme = 0;// 0 = green, 1 = amber, 2 = cyan
    int m_decay_rate = 3;    // the entries a pixel loses a frame
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// Dark green to green to white
constexpr neutrino::palette_stop p1_green[] = {
    {0, {0, 20, 0}}, {165, {40, 254, 30}}, {166, {41, 255, 31}}, {255, {255, 255, 255}}
};
// Dark brown to amber to white
constexpr neutrino::palette_stop p3_amber[] = {
    {0, {40, 10, 0}}, {165, {254, 159, 15}}, {166, {255, 160, 16}}, {255, {255, 255, 255}}
};
// Dark blue to cyan to white
constexpr neutrino::palette_stop ice_cyan[] = {
    {0, {0, 20, 40}}, {165, {20, 219, 254}}, {166, {21, 220, 255}}, {255, {255, 255, 255}}
};
constexpr std::array <palette_theme, 3> themes{p1_green, p3_amber, ice_cyan};

} // namespace

phosphor_lissajous::phosphor_lissajous() {
    reset();
}

void phosphor_lissajous::init_palette() {
    set_palette_gradient(canvas(), themes[m_phosphor_theme]);
    canvas().set_palette_color(0, neutrino::color(4, 6, 12)); // the background, near black
}

void phosphor_lissajous::reset() {
    m_spin.reset();
    m_zoom = 220.0f;
    m_time = 0.0f;
    m_curve_mode = 0;
    m_phosphor_theme = 0;
    m_decay_rate = 3;
    init_palette();
    canvas().clear(0);
}

euler::vec3 <float> phosphor_lissajous::evaluate_curve(float t) const {
    switch (m_curve_mode) {
    case 0: {
        // A trefoil knot
        const float x = 25.0f * (euler::sin(t) + 2.0f * euler::sin(2.0f * t));
        const float y = 25.0f * (euler::cos(t) - 2.0f * euler::cos(2.0f * t));
        const float z = 25.0f * (-euler::sin(3.0f * t));
        return euler::vec3 <float>{x, y, z};
    }
    case 1: {
        // A 3:4:5 Lissajous curve
        const float x = 65.0f * euler::sin(3.0f * t);
        const float y = 60.0f * euler::sin(4.0f * t + 0.7f);
        const float z = 60.0f * euler::cos(5.0f * t + 1.2f);
        return euler::vec3 <float>{x, y, z};
    }
    case 2: {
        // A torus knot, p = 3 and q = 5
        const float r = 48.0f + 20.0f * euler::cos(5.0f * t);
        const float x = r * euler::cos(3.0f * t);
        const float y = r * euler::sin(3.0f * t);
        const float z = 24.0f * euler::sin(5.0f * t);
        return euler::vec3 <float>{x, y, z};
    }
    case 3: {
        // A lemniscate of Gerono, a figure eight, in a plane tilted about the x axis (z a multiple of y)
        const auto [sin_t, cos_t] = euler::sincos(t);
        const float x = 65.0f * cos_t;
        const float y = 65.0f * sin_t * cos_t;
        const float z = 40.0f * euler::sin(2.0f * t);
        return euler::vec3 <float>{x, y, z};
    }
    default:
        return euler::vec3 <float>{0.0f, 0.0f, 0.0f};
    }
}

void phosphor_lissajous::step(float delta, const neutrino::input_snapshot& in) {
    // Every curve is a sum of whole multiples of t, so the clock wraps by one turn
    m_time = euler::mod(m_time + delta * 1.5f, euler::constants <float>::two_pi);

    if (in.pressed(neutrino::key::k)) {
        m_curve_mode = cycle(m_curve_mode, 4);
        canvas().clear(0);
    }

    if (in.pressed(neutrino::key::c)) {
        m_phosphor_theme = cycle(m_phosphor_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    // Up keeps the trails longer, Down shorter
    if (in.pressed(neutrino::key::up))   m_decay_rate = euler::max(1, m_decay_rate - 1);
    if (in.pressed(neutrino::key::down)) m_decay_rate = euler::min(8, m_decay_rate + 1);

    m_zoom = euler::clamp(m_zoom + 100.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 100.0f, 400.0f);

    // Left and Right steer the spin; Up and Down set the decay
    m_spin.steer(euler::vec2 <float>{held_arrows(in).x(), 0.0f}, delta);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_spin.advance(delta);

    for (int i = m_frames.advance(neutrino::sim_duration(delta)); i > 0; --i) {
        draw_frame();
    }
}

void phosphor_lissajous::draw_frame() {
    // The camera 200 from the curve's centre
    const perspective_params view{.focal = m_zoom, .camera = 200.0f};

    // Every pixel dimmed by the decay
    const index_table decayed = decay_table(static_cast <std::uint8_t>(m_decay_rate));

    WITH_PIXELS(canvas(), px) {
        remap_indices(px, decayed);
    }

    // 160 points of the curve from the clock on
    constexpr int sample_steps = 160;
    constexpr float step_dt = 0.007f;

    for (int i = 0; i < sample_steps; ++i) {
        const float t = m_time + static_cast <float>(i) * step_dt;
        const euler::vec3 <float> local_pos = evaluate_curve(t);

        const euler::vec3 <float> rot_pos = m_spin.orientation().rotate(local_pos);

        const std::optional <projected_point> projected = perspective(rot_pos, view);
        if (!projected) continue;
        const euler::point2 <int> at = euler::floor(projected->position);

        // A disc and its brighter centre
        canvas().draw_circle_fill(at.x, at.y, 1, 230);
        canvas().draw_point(at.x, at.y, 255);
    }
}

void phosphor_lissajous::draw() {

}

std::unique_ptr <effect_base> make_phosphor_lissajous() {
    return std::make_unique <phosphor_lissajous>();
}

} // namespace demoscene
