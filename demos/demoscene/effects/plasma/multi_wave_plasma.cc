#include "plasmas.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"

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
 * @brief The gallery's own plasma, not a port: four sine fields summed and shown through a
 *        rotating palette.
 *
 * Demonstrates:
 * - 2D wave superposition combining Cartesian and circular trigonometric fields.
 * - Genuine 1990s hardware palette cycling: rotating palette entries 1..255 in the DAC registers.
 * - euler::radian phase animation.
 */
class multi_wave_plasma final : public canvas_effect {
public:
    multi_wave_plasma();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "C(x, y) = sin(k₁x + φ₁) + sin(k₂y + φ₂) + sin(k₃·dist(x,y) + φ₃); Palette Cycle";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own plasma: an interference pattern of harmonic sine waves combined with "
               "continuous palette DAC rotation.";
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
    // Reconstruct the classic psychedelic 4-phase demoscene cycle palette:
    // Red -> Gold -> Cyan/Aquamarine -> Electric Violet -> Red
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));

    // 1..255: one turn of sinusoidal color components shifted by 120° (2π/3)
    set_palette_curve(canvas(), 1, 255, sine_rainbow{1.0f, 127.0f, 127.0f});
}

void multi_wave_plasma::reset() {
    m_cycle_speed = 2;
    m_cycling_enabled = true;
    rebuild_palette();
    canvas().clear(0);
}

void multi_wave_plasma::step(float delta, const neutrino::input_snapshot& in) {
    // Interactive controls
    if (in.pressed(neutrino::key::p)) m_cycling_enabled = !m_cycling_enabled;
    if (in.pressed(neutrino::key::right)) m_cycle_speed = euler::clamp(m_cycle_speed + 1, -10, 10);
    if (in.pressed(neutrino::key::left))  m_cycle_speed = euler::clamp(m_cycle_speed - 1, -10, 10);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // Advance wave phases using euler::radian, each within the period it is read at: the x phase
    // also enters at half rate, so it wraps by two turns, the others by one
    constexpr float two_turns = 2.0f * euler::constants <float>::two_pi;
    m_phase_x = euler::radian <float>(euler::mod(m_phase_x.value() + 1.2f * delta, two_turns));
    m_phase_y = euler::wrap_positive(m_phase_y + euler::radian <float>(1.6f * delta));
    m_phase_rad = euler::wrap_positive(m_phase_rad + euler::radian <float>(2.0f * delta));

    // 1990s Hardware Palette Cycling: rotate colors in DAC registers, each entry taking the
    // colour of the entry m_cycle_speed above it
    if (m_cycling_enabled && m_cycle_speed != 0) {
        canvas().cycle_palette(1, 255, -m_cycle_speed);
    }
}

void multi_wave_plasma::draw() {
    // 2D Trigonometric Superposition Field
    const euler::vec2 <float> centre{160.0f, 100.0f};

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
