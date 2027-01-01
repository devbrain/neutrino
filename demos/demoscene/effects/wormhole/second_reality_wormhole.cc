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
 * @brief A tunnel of rings whose centres lie along a Lissajous curve, each ring further along
 *        it the further in it is, so the tunnel bends and sways.
 *
 * A frame draws rings of 90 dots, one every 4°, 1.15 times as wide as tall, from radius 10 out
 * to 220; the gap to the next ring starts at 2 and grows by 0.25 a ring, and each ring is a
 * palette entry brighter, from 10, held at 31 from the 22nd ring out, so they spread out and
 * brighten towards the viewer. The
 * ring of radius r is centred at (160 + a·cos(φx + k), 100 + 45·sin(φy + 1.25k)), k = 0.02·(220 -
 * r): the smaller, further rings are further along the curve. φx and φy turn at 2.4 and 3 radians
 * a second times the speed, so the bends travel out towards the viewer.
 *
 * After: the gallery's own, after the idea of WORMHOLE.PAS (Bas van Gaalen); not a translation.
 * Up and Down change the speed, Left and Right how far the rings sway across (a), and R puts both
 * back.
 */
class second_reality_wormhole final : public canvas_effect {
public:
    second_reality_wormhole();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "Polar rings: P(r, θ) = Center(t, r) + (r·cos θ, r·sin θ)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own WORMHOLE: rings of dots centred along a Lissajous curve, each further along it "
               "the further in it is, so they make a bending tunnel.";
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
    canvas().clear(0);

    // 0 black, 1 to 31 from dark blue to a bluish white
    set_palette_curve(canvas(), 0, 31, power_ramp{{200.0f, 2.5f}, {230.0f, 1.5f}, {255.0f}});
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));
}

void second_reality_wormhole::step(float delta, const neutrino::input_snapshot& in) {
    m_speed = euler::clamp(m_speed + 1.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.2f, 3.0f);
    m_sway.x() = euler::clamp(
        m_sway.x() + 20.0f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), 10.0f, 100.0f);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // The curve's phases, each within one turn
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

    // The rings from the far one, of radius 10, out to 220, brighter as they come nearer
    float r = 10.0f;
    float r_step = 2.0f;

    for (int ring = 0; r < 220.0f; ++ring) {
        const auto color_idx = static_cast <std::uint8_t>(euler::min(10 + ring, 31));

        // The ring's centre: rings further down the tunnel further along the curve, so it bends
        const float depth_factor = (220.0f - r) * 0.02f;
        const euler::radian <float> ring_angle_x = m_phase_x + euler::radian <float>(depth_factor);
        const euler::radian <float> ring_angle_y = m_phase_y + euler::radian <float>(depth_factor * 1.25f);

        const euler::point2 <float> ring_centre{orbit(ring_angle_x.value(), ring_path.x),
                                               orbit(ring_angle_y.value(), ring_path.y)};

        // A dot every 4°
        constexpr int angle_step_deg = 4;
        for (int deg = 0; deg < 360; deg += angle_step_deg) {
            const euler::radian <float> theta = euler::degree <float>(static_cast <float>(deg));

            // The rings are 1.15 times as wide as tall
            const float aspect_scale_x = 1.15f;
            const auto [sin_theta, cos_theta] = euler::sincos(theta);
            const euler::point2 <int> at =
                euler::floor(ring_centre + euler::vec2 <float>{r * aspect_scale_x * cos_theta, r * sin_theta});

            canvas().draw_point(at.x, at.y, color_idx);
        }

        r += r_step;
        r_step += 0.25f; // the gap grows as the rings come nearer
    }
}

std::unique_ptr <effect_base> make_second_reality_wormhole() {
    return std::make_unique <second_reality_wormhole>();
}

} // namespace demoscene
