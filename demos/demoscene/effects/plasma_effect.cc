#include "effect_base.hh"
#include "../screen.hh"
#include "../effects.hh"

#include <euler/angles/radian.hh>
#include <cmath>
#include <numbers>
#include <algorithm>

namespace demoscene {

namespace {

/**
 * @brief Reconstruction of Bas van Gaalen's multi-wave Plasma (PLASMA1.PAS).
 *
 * Demonstrates:
 * - 2D wave superposition combining Cartesian and circular trigonometric fields.
 * - Genuine 1990s hardware palette cycling: rotating palette entries 1..255 in the DAC registers.
 * - euler::radian phase animation.
 */
class plasma_effect final : public effect_base {
public:
    plasma_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void rebuild_palette();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    euler::radian<float> m_phase_x{0.0f};
    euler::radian<float> m_phase_y{0.0f};
    euler::radian<float> m_phase_rad{0.0f};

    int m_cycle_speed = 2;
    bool m_cycling_enabled = true;
};

} // namespace

plasma_effect::plasma_effect() {
    reset();
}

void plasma_effect::rebuild_palette() {
    // Reconstruct the classic psychedelic 4-phase demoscene cycle palette:
    // Red -> Gold -> Cyan/Aquamarine -> Electric Violet -> Red
    m_canvas.set_palette_color(0, neutrino::color(0, 0, 0));

    constexpr float two_pi = 2.0f * std::numbers::pi_v<float>;
    for (int i = 1; i <= 255; ++i) {
        const float t = static_cast<float>(i - 1) / 254.0f;
        const float angle = t * two_pi;

        // Sinusoidal color components shifted by 120° (2π/3)
        const uint8_t r = static_cast<uint8_t>(127.0f + 127.0f * std::sin(angle));
        const uint8_t g = static_cast<uint8_t>(127.0f + 127.0f * std::sin(angle + two_pi / 3.0f));
        const uint8_t b = static_cast<uint8_t>(127.0f + 127.0f * std::sin(angle + 2.0f * two_pi / 3.0f));

        m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
    }
}

void plasma_effect::reset() {
    rebuild_palette();
    m_canvas.clear(0);
}

void plasma_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());

    // Interactive controls
    if (in.pressed(neutrino::key::p)) m_cycling_enabled = !m_cycling_enabled;
    if (in.held(neutrino::key::right)) m_cycle_speed = std::min(10, m_cycle_speed + 1);
    if (in.held(neutrino::key::left))  m_cycle_speed = std::max(-10, m_cycle_speed - 1);

    if (in.pressed(neutrino::key::r)) {
        m_cycle_speed = 2;
        m_cycling_enabled = true;
        rebuild_palette();
    }

    // Advance wave phases using euler::radian
    m_phase_x += euler::radian<float>(1.2f * dt_sec);
    m_phase_y += euler::radian<float>(1.6f * dt_sec);
    m_phase_rad += euler::radian<float>(2.0f * dt_sec);

    // 1990s Hardware Palette Cycling: rotate colors in DAC registers, each entry taking the
    // colour of the entry m_cycle_speed above it
    if (m_cycling_enabled && m_cycle_speed != 0) {
        m_canvas.cycle_palette(1, 255, -m_cycle_speed);
    }
}

void plasma_effect::render(const neutrino::rect& viewport) {
    // 2D Trigonometric Superposition Field
    constexpr float center_x = 160.0f;
    constexpr float center_y = 100.0f;

    const float ph_x = m_phase_x.value();
    const float ph_y = m_phase_y.value();
    const float ph_rad = m_phase_rad.value();

    WITH_PIXELS(m_canvas, px) {
        for (int y = 0; y < screen_height; ++y) {
            const auto row = px.row(y);
            const float fy = static_cast<float>(y);
            const float dy = fy - center_y;
            const float dy_sq = dy * dy;

            const float wave_y = std::sin(fy * 0.05f + ph_y);

            for (int x = 0; x < screen_width; ++x) {
                const float fx = static_cast<float>(x);
                const float dx = fx - center_x;

                const float wave_x = std::sin(fx * 0.04f + ph_x);
                const float wave_diag = std::sin((fx + fy) * 0.03f + ph_x * 0.5f);
                const float dist = std::sqrt(dx * dx + dy_sq);
                const float wave_radial = std::sin(dist * 0.07f - ph_rad);

                // Sum of 4 sinusoidal fields: range [-4.0, 4.0]
                const float sum = wave_x + wave_y + wave_diag + wave_radial;

                // Map [-4, 4] to palette indices [1, 255]
                const int color_idx = 1 + static_cast<int>((sum + 4.0f) * 31.75f);
                row[static_cast<size_t>(x)] = static_cast<uint8_t>(std::clamp(color_idx, 1, 255));
            }
        }
    }

    m_canvas.present(viewport);
}

namespace {
const registration card{{
    .number = 5,
    .name = "Multi-Wave Sine Plasma",
    .original_file = "PLASMA1.PAS (1994)",
    .author = "Bas van Gaalen",
    .math_formula = "C(x, y) = sin(k₁x + φ₁) + sin(k₂y + φ₂) + sin(k₃·dist(x,y) + φ₃); Palette Cycle",
    .description = "Interference pattern of harmonic sine waves combined with continuous palette DAC rotation.",
    .controls_hint = "P: Toggle Palette Cycling | Arrows: Cycle Speed | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<plasma_effect>();
    }}};
} // namespace

} // namespace demoscene
