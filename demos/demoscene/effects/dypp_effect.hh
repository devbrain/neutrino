#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/font.hh>

#include <array>
#include <string>
#include <vector>

namespace demoscene {

/**
 * @brief Reconstruction of the classic DOS/Amiga DYPP Sinus Scroller (SCR_DYPP.PAS).
 *
 * Demonstrates:
 * - Different-Y-Pixel-Position (DYPP) column displacement along compound sine waves.
 * - Dynamic 8x8 BIOS font glyph rasterization and horizontal smooth pixel scrolling.
 * - 3D shaded ribbon extrusion with drop shadow and multi-gradient color ramps.
 * - Interactive wave harmonics, amplitude modulation, and text message switching.
 */
class dypp_effect final : public effect_base {
public:
    dypp_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    float m_scroll_pos = 0.0f;
    float m_scroll_speed = 90.0f;
    float m_time = 0.0f;
    float m_amp1 = 28.0f;
    float m_amp2 = 14.0f;

    size_t m_current_text_idx = 0;
    std::vector<std::string> m_messages;
    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    std::vector<neutrino::bitmask> m_masks; // each message's pixels, 1x

    struct star {
        float x, y, speed;
        uint8_t color;
    };
    std::vector<star> m_stars;
};

} // namespace demoscene
