#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>

namespace demoscene {

/**
 * @brief Water Surface Reflection, Horizon Ripling & Optical Wave Distortion.
 *
 * Origin: Classic demoscene scenery effect (Pierre-Jean Turpeau / reflet.c, Amiga/PC intro art).
 *
 * Demonstrates:
 * - Dynamic water mirror reflection with compound trigonometric wave displacement:
 *   y_refl(j) = H_sky - j + A_v · sin(j/λ_v + ω_v t) · (j / d);
 *   x_refl(j) = A_h · cos(j/λ_h + ω_h t) · (j / d).
 * - Multi-bank VGA palette partitioning (0..127 skyline / 128..255 tinted watery reflection).
 * - Procedural demoscene skylines (Cyberpunk Metropolis, Alpine Sunset, Cosmic Citadel).
 * - Interactive wind agitation, wave amplitude, and palette themes.
 */
class water_reflection_effect final : public effect_base {
public:
    water_reflection_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();
    void generate_skyline();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    static constexpr int horizon_y = 100;
    std::vector<uint8_t> m_skyline_buffer;

    int m_skyline_type = 0;  // 0 = Cyberpunk Metropolis, 1 = Alpine Sunset Peaks, 2 = Cosmic Citadel
    int m_theme = 0;         // 0 = Twilight Indigo, 1 = Golden Amber Sunset, 2 = Emerald Aurora
    float m_wave_amp = 1.0f;
    float m_wind_speed = 1.0f;
    float m_time = 0.0f;
};

} // namespace demoscene
