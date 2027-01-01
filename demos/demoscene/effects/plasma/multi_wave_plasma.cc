#include "plasmas.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"
#include "../../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A plasma of four sine waves summed per pixel, shown through a turning palette.
 *
 * Each pixel sums sin(0.04x + φx), sin(0.05y + φy), sin(0.03(x + y) + φx/2) and
 * sin(0.07r - φr), r its distance from the centre, and maps the sum's -4 to 4 onto entries 1 to
 * 255. The phases grow 1.2, 1.6 and 2 radians a second, so the bands drift and the rings spread
 * outward. The palette is three sines a third of a turn apart, lime, red, violet, cyan and back
 * to lime, and each step every entry takes the colour of the one the cycle speed above it, so
 * the colours also flow through the bands.
 *
 * After: the gallery's own; not a translation. P stops and starts the cycling, Left and Right set
 * its speed from -10 to 10 entries a step, R resets the palette and the cycling.
 */
class multi_wave_plasma final : public canvas_effect {
public:
    multi_wave_plasma();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "C(x, y) = sin(0.04x + φx) + sin(0.05y + φy) + sin(0.03(x + y) + φx/2) + sin(0.07r - φr); "
               "entries 1 to 255 cycled";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own plasma: four sine waves, across, down, diagonal and round the centre, summed "
               "and shown through a turning palette.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void rebuild_palette();

    euler::radian <float> m_phase_x{0.0f};
    euler::radian <float> m_phase_y{0.0f};
    euler::radian <float> m_phase_rad{0.0f};

    int m_cycle_speed = 2;
    bool m_cycling_enabled = true;
};

} // namespace

multi_wave_plasma::multi_wave_plasma() {
    reset();
}

void multi_wave_plasma::rebuild_palette() {
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));

    // 1..255: one turn of three sines 120° apart, lime to red to violet to cyan and back to lime
    set_palette_curve(canvas(), 1, 255, sine_rainbow{1.0f, 127.0f, 127.0f});
}

void multi_wave_plasma::reset() {
    m_cycle_speed = 2;
    m_cycling_enabled = true;
    rebuild_palette();
    canvas().clear(0);
}

void multi_wave_plasma::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::p)) m_cycling_enabled = !m_cycling_enabled;
    if (in.pressed(neutrino::key::right)) m_cycle_speed = euler::clamp(m_cycle_speed + 1, -10, 10);
    if (in.pressed(neutrino::key::left))  m_cycle_speed = euler::clamp(m_cycle_speed - 1, -10, 10);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // The phases, each kept within the period it is read at: the x phase also enters at half
    // rate, so it wraps by two turns, the others by one
    constexpr float two_turns = 2.0f * euler::constants <float>::two_pi;
    m_phase_x = euler::radian <float>(euler::mod(m_phase_x.value() + 1.2f * delta, two_turns));
    m_phase_y = euler::wrap_positive(m_phase_y + euler::radian <float>(1.6f * delta));
    m_phase_rad = euler::wrap_positive(m_phase_rad + euler::radian <float>(2.0f * delta));

    // Each entry takes the colour of the entry m_cycle_speed above it
    if (m_cycling_enabled && m_cycle_speed != 0) {
        canvas().cycle_palette(1, 255, -m_cycle_speed);
    }
}

void multi_wave_plasma::draw() {
    const euler::vec2 <float> centre = screen_centre.vec();

    const float ph_x = m_phase_x.value();
    const float ph_y = m_phase_y.value();
    const float ph_rad = m_phase_rad.value();

    WITH_PIXELS(canvas(), px) {
        shade_pixels(px, [ph_x, ph_y, ph_rad, centre](int x, int y) -> std::uint8_t {
            const float fy = static_cast <float>(y);
            const float fx = static_cast <float>(x);

            const float wave_y = euler::sin(fy * 0.05f + ph_y);
            const float wave_x = euler::sin(fx * 0.04f + ph_x);
            const float wave_diag = euler::sin((fx + fy) * 0.03f + ph_x * 0.5f);
            const float dist = euler::length(euler::vec2 <float>{fx, fy} - centre);
            const float wave_radial = euler::sin(dist * 0.07f - ph_rad);

            // Sum of 4 sinusoidal fields: range [-4.0, 4.0]
            const float sum = wave_x + wave_y + wave_diag + wave_radial;

            // Map [-4, 4] to palette indices [1, 255]
            const int color_idx = 1 + static_cast <int>((sum + 4.0f) * 31.75f);
            return static_cast <std::uint8_t>(euler::clamp(color_idx, 1, 255));
        });
    }
}

std::unique_ptr <effect_base> make_multi_wave_plasma() {
    return std::make_unique <multi_wave_plasma>();
}

} // namespace demoscene
