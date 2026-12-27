#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <array>
#include <vector>

namespace demoscene {

/**
 * @brief Reconstruction of the classic Amiga/DOS Copper & Raster Bars (COPPER5.PAS).
 *
 * Demonstrates:
 * - Real-time additive raster bar intensity interference.
 * - Cylindrical specular lighting gradients across metallic bars.
 * - Dynamic perspective mirror reflection floor.
 * - Multiple iconic color themes (Metallic Copper, Synthwave Neon, Rainbow Spectrum).
 */
class copper_effect final : public effect_base {
public:
    copper_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();

    struct bar_desc {
        float freq;
        float amp;
        float phase;
        int height;
        neutrino::color base_color;
    };

    void init_palette();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    std::vector<bar_desc> m_bars;

    float m_time = 0.0f;
    float m_speed = 1.0f;
    int m_bar_count = 6;
    int m_palette_theme = 0; // 0 = Metallic Copper, 1 = Synthwave Neon, 2 = Rainbow Spectrum
    bool m_mirror_floor = true;
};

} // namespace demoscene
