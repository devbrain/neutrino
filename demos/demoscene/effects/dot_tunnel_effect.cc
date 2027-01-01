#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"
#include "../gallery/view3d.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/complex/complex.hh>
#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

namespace demoscene {

namespace {

/**
 * @brief A dot tunnel: rings of dots at steps of depth, the camera flying through them and each
 *        ring moved aside by sines of its depth, so the tunnel bends.
 *
 * 48 rings of 64 dots, radius 85, stand 6 apart along z. The flight adds the speed to a
 * distance each step, and ring k's depth is (6k - distance) mod 288, so a ring that passes the
 * camera comes back at the far end. Each ring is moved by (48 sin(0.022z + 2.2t),
 * 36 cos(0.018z - 1.8t)) times the sway, and with the twist turned by 0.035z + 1.5t, then its
 * dots are projected at 165/z; rings nearer than 3.5 are left out. The rings are drawn from the
 * farthest to the nearest, each in the colour 20 + 235·(288 - z)/288, so the near are brighter,
 * and those nearer than 32 as 2 by 2 dots.
 *
 * After: the gallery's own, after the idea of dottunnel.cpp and dottunnel2.cpp (Johan Gardhage,
 * Demoresearch); not a translation. Space changes the colours, T turns the twist on and off, Up
 * and Down change the sway, + and - the speed, R starts again.
 */
class dot_tunnel_effect final : public canvas_effect {
public:
    dot_tunnel_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    static constexpr int num_rings = 48;
    static constexpr int dots_per_ring = 64;
    static constexpr float ring_spacing = 6.0f;
    static constexpr float total_depth = static_cast <float>(num_rings) * ring_spacing; // the tunnel's length

    void init_palette();
    void init_ring_coords();

    // The dots of a ring of radius 1, from angle 0 on
    std::array <euler::complex <float>, dots_per_ring> m_ring{};

    enum class theme { cyan, green, gold, pale_blue, count };
    theme m_theme = theme::cyan;
    bool m_spiral_twist = true;

    float m_flight_z = 0.0f;
    float m_flight_speed = 28.0f;
    float m_sway_amp = 1.0f;
};

} // namespace

dot_tunnel_effect::dot_tunnel_effect() {
    init_palette();
    init_ring_coords();
    reset();
}

void dot_tunnel_effect::init_ring_coords() {
    constexpr float pi2 = euler::constants <float>::two_pi;
    for (int j = 0; j < dots_per_ring; ++j) {
        const float theta = (static_cast <float>(j) / static_cast <float>(dots_per_ring)) * pi2;
        m_ring[static_cast <std::size_t>(j)] = euler::complex <float>::polar(1.0f, euler::radian <float>(theta));
    }
}

void dot_tunnel_effect::init_palette() {
    switch (m_theme) {
    case theme::cyan: // navy through cyan to white, the knee halfway, between entries 127 and 128
        set_palette_gradient(canvas(), {{0, {0, 40, 120}}, {127, {40, 219, 254}},
                                        {128, {41, 220, 255}}, {255, {255, 255, 255}}});
        break;
    case theme::green: // dark green to mint
        set_palette_curve(canvas(), 0, 255, power_ramp{{140.0f, 2.0f}, {225.0f, 1.0f, 30.0f}, {120.0f}});
        break;
    case theme::gold: // black through red to gold
        set_palette_curve(canvas(), 0, 255, pale_gold_ramp);
        break;
    case theme::pale_blue: // grey-blue to white, blue reaching 255 at entry 242
        set_palette_gradient(canvas(), {{0, {80, 120, 160}}, {242, {246, 248, 255}}, {255, {255, 255, 255}}});
        break;
    case theme::count:
        break;
    }
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));
}

void dot_tunnel_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_flight_z = 0.0f;
    m_flight_speed = 28.0f;
    m_sway_amp = 1.0f;
    reset_time();
}

void dot_tunnel_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_theme = cycle(m_theme, theme::count);
        init_palette();
    }

    if (in.pressed(neutrino::key::t)) {
        m_spiral_twist = !m_spiral_twist;
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_flight_speed = euler::clamp(m_flight_speed + 25.0f * delta * held_plus_minus(in), 5.0f, 80.0f);

    m_sway_amp = euler::clamp(
        m_sway_amp + 1.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.0f, 2.5f);

    // The rings' depths read the flight only round the tunnel's length, so it wraps by that
    m_flight_z = euler::mod(m_flight_z + m_flight_speed * delta, total_depth);
}

void dot_tunnel_effect::draw() {
    canvas().clear(0);
    WITH_PIXELS(canvas(), px) {
        constexpr float tunnel_radius = 85.0f;
        // Rings closer than 3.5 are behind the camera or clip it
        const perspective_params view{.focal = 165.0f, .min_depth = 3.5f};

        // The rings' depths, which the flight wraps round the tunnel's length
        std::array <float, num_rings> depths{};
        for (int ring_idx = 0; ring_idx < num_rings; ++ring_idx) {
            const float base_z = static_cast <float>(ring_idx) * ring_spacing;
            depths[static_cast <std::size_t>(ring_idx)] = euler::mod(base_z - m_flight_z, total_depth);
        }

        // A dot, and the larger one of the close rings
        static constexpr std::array <std::uint8_t, 1> dot_weights{1};
        static constexpr std::array <std::uint8_t, 4> big_dot_weights{1, 1, 1, 1};
        const footprint dot{1, 1, {0, 0}, dot_weights};
        const footprint big_dot{2, 2, {0, 0}, big_dot_weights};

        // The farthest ring first, so the nearer cover it
        for (const std::size_t ring : back_to_front(depths)) {
            const float z = depths[ring];

            // The sway: the ring moved aside by sines of its depth and the time
            const euler::vec2 <float> sway{euler::sin(z * 0.022f + time() * 2.2f) * 48.0f * m_sway_amp,
                                          euler::cos(z * 0.018f - time() * 1.8f) * 36.0f * m_sway_amp};

            // The twist: the ring turned by its depth and the time
            const float twist = m_spiral_twist ? (z * 0.035f + time() * 1.5f) : 0.0f;
            const euler::complex <float> twist_turn = euler::complex <float>::polar(1.0f, euler::radian <float>(twist));

            const float depth_ratio = euler::saturate((total_depth - z) / total_depth);
            const std::uint8_t dot_color = static_cast <std::uint8_t>(20.0f + depth_ratio * 235.0f);
            const footprint& shape = z < 32.0f ? big_dot : dot;

            for (const euler::complex <float>& ring_dot : m_ring) {
                const euler::complex <float> turned = ring_dot * twist_turn;
                const euler::vec2 <float> world =
                    euler::vec2 <float>{turned.real(), turned.imag()} * tunnel_radius + sway;

                const std::optional <projected_point> projected =
                    perspective(euler::vec3 <float>{world.x(), world.y(), z}, view);
                if (!projected) continue;

                const euler::point2 <int> at = euler::floor(projected->position);
                stamp(px, {at.x, at.y}, shape, [dot_color](std::uint8_t, std::uint8_t) { return dot_color; });
            }
        }
    }
}

namespace {
const registration card{{
    .number = 45,
    .name = "3D Concentric Ring Dot Tunnel",
    .summary = "Flying through rings of glowing dots",
    .original_file = "the gallery's own, after dottunnel.cpp & dottunnel2.cpp (Demoresearch)",
    .author = "the gallery, after Johan Gardhage",
    .math_formula = "x_s = x_c + 165·(R·cos θ + x_sway) / z_i; y_s = y_c + 165·(R·sin θ + y_sway) / z_i",
    .description = "A flight through 48 rings of dots in perspective, each ring moved aside by sines of its depth "
                   "so the tunnel bends.",
    .controls_hint = "Space: Color Theme | T: Spiral Twist | Up/Down: Sway | +/-: Flight Speed | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <dot_tunnel_effect>();
    }}};
} // namespace

} // namespace demoscene
