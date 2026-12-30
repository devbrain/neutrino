#include "wormholes.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/orbit.hh"
#include "../../gallery/themes.hh"
#include "../../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>

#include <euler/angles/degree.hh>
#include <euler/angles/radian.hh>
#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>

#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Reconstruction of Bas van Gaalen's iconic Wormhole effect (WORMHOLE.PAS).
 *
 * Demonstrates:
 * - Concentric polar circle extrusion along harmonic Lissajous orbits.
 * - Modern euler::radian<float> angle arithmetic replacing integer trig tables.
 * - Depth-cued palette gradients on a Mode 13h canvas.
 */
class second_reality_wormhole final : public canvas_effect {
public:
    second_reality_wormhole();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "Polar rings: P(r, θ) = Center(t, r) + (r·cos θ, r·sin θ)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "WORMHOLE: concentric rings swept along a dual-frequency Lissajous curve creating a tunnel illusion.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    euler::radian <float> m_phase_x{0.0f};
    euler::radian <float> m_phase_y{0.0f};
    float m_speed = 1.0f;
    euler::vec2 <float> m_sway{60.0f, 45.0f}; // how far the rings' centres swing across and down
};

} // namespace

second_reality_wormhole::second_reality_wormhole() {
    reset();
}

void second_reality_wormhole::reset() {
    m_speed = 1.0f;
    m_sway = euler::vec2 <float>{60.0f, 45.0f};
    // Reconstruct the deep twilight-to-electric-blue demoscene gradient
    canvas().clear(0);

    // Color ramp: 0 = black, 1..31 = deep blue to cyan-white highlight
    set_palette_curve(canvas(), 0, 31, power_ramp{{200.0f, 2.5f}, {230.0f, 1.5f}, {255.0f}});
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));
}

void second_reality_wormhole::step(float delta, const neutrino::input_snapshot& in) {
    // Interactive controls
    m_speed = euler::clamp(m_speed + 1.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.2f, 3.0f);
    m_sway.x() = euler::clamp(
        m_sway.x() + 20.0f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), 10.0f, 100.0f);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // Advance Lissajous orbit phases using euler::radian, each within one turn
    constexpr float omega_x = 2.4f;
    constexpr float omega_y = 3.0f;
    m_phase_x = euler::wrap_positive(m_phase_x + euler::radian <float>(omega_x * m_speed * delta));
    m_phase_y = euler::wrap_positive(m_phase_y + euler::radian <float>(omega_y * m_speed * delta));
}

void second_reality_wormhole::draw() {
    canvas().clear(0);

    // The rings' centres swing round the screen's centre, across on a cosine of their phase and
    // down on a sine
    const orbit_params ring_path{.x = {.centre = 160.0f, .amplitude = m_sway.x(), .shape = wave::cosine},
                                 .y = {.centre = 100.0f, .amplitude = m_sway.y()}};

    // Render concentric tunnel rings from distant center (r=10) outward to near screen (r=220),
    // brighter as they come nearer
    float r = 10.0f;
    float r_step = 2.0f;

    for (int ring = 0; r < 220.0f; ++ring) {
        const auto color_idx = static_cast <std::uint8_t>(euler::min(10 + ring, 31));

        // Compute center of this specific depth ring using euler::radian
        // Rings further down the tunnel lag behind in phase, creating the twist
        const float depth_factor = (220.0f - r) * 0.02f;
        const euler::radian <float> ring_angle_x = m_phase_x + euler::radian <float>(depth_factor);
        const euler::radian <float> ring_angle_y = m_phase_y + euler::radian <float>(depth_factor * 1.25f);

        const euler::point2 <float> ring_centre{orbit(ring_angle_x.value(), ring_path.x),
                                               orbit(ring_angle_y.value(), ring_path.y)};

        // Sweep polar circle in steps
        constexpr int angle_step_deg = 4;
        for (int deg = 0; deg < 360; deg += angle_step_deg) {
            const euler::radian <float> theta = euler::degree <float>(static_cast <float>(deg));

            // Aspect ratio correction: Mode 13h had rectangular 5:6 pixels (320x200 on 4:3 CRT)
            const float aspect_scale_x = 1.15f;
            const auto [sin_theta, cos_theta] = euler::sincos(theta);
            const euler::point2 <int> at =
                euler::floor(ring_centre + euler::vec2 <float>{r * aspect_scale_x * cos_theta, r * sin_theta});

            canvas().draw_point(at.x, at.y, color_idx);
        }

        r += r_step;
        r_step += 0.25f; // Ring spacing grows linearly as the rings approach the camera
    }
}

std::unique_ptr <effect_base> make_second_reality_wormhole() {
    return std::make_unique <second_reality_wormhole>();
}

} // namespace demoscene
