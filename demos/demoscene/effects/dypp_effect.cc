#include "effect_base.hh"
#include "../screen.hh"
#include "../effects.hh"

#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/font.hh>
#include <array>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <neutrino/video/text/draw_text.hh>

namespace demoscene {

namespace {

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

} // namespace

dypp_effect::dypp_effect() {
    m_messages = {
        "THIS THING IS CALLED A DYPP: DIFFERENT-Y-PIXEL-POSITION... UH HUH HUH HUH M... HEY BEAVIS, YOU SAID 'PIXEL'!           ",
        "GREETINGS TO ALL DEMOMAKERS! NEUTRINO RECONSTRUCTION OF BAS VAN GAALEN'S 1994 DOS DEMOS!           ",
        "COMPOUND SINE WAVES + 256 VGA PALETTE + 8x8 BIOS FONT = THE 90s DEMOSCENE MAGIC!           "
    };
    for (const auto& msg : m_messages) {
        m_masks.push_back(neutrino::text_mask(msg, m_font));
    }

    // Initialize 60 starry backdrop particles
    for (int i = 0; i < 60; ++i) {
        const float sx = static_cast<float>((i * 73 + 19) % screen_width);
        const float sy = static_cast<float>((i * 47 + 11) % screen_height);
        const float spd = 20.0f + static_cast<float>((i % 3) * 25);
        const uint8_t col = static_cast<uint8_t>(1 + (i % 5));
        m_stars.push_back({sx, sy, spd, col});
    }

    reset();
}

void dypp_effect::init_palette() {
    // 0: Deep space background
    m_canvas.set_palette_color(0, neutrino::color(4, 4, 12));

    // 1..5: Star brightness levels
    m_canvas.set_palette_color(1, neutrino::color(40, 40, 70));
    m_canvas.set_palette_color(2, neutrino::color(80, 90, 130));
    m_canvas.set_palette_color(3, neutrino::color(140, 150, 190));
    m_canvas.set_palette_color(4, neutrino::color(200, 210, 240));
    m_canvas.set_palette_color(5, neutrino::color(255, 255, 255));

    // 6: Ribbon shadow
    m_canvas.set_palette_color(6, neutrino::color(12, 10, 25));

    // 10..33: 24-level vertical ribbon gradient (Crest specular to deep violet base)
    for (int i = 0; i < 24; ++i) {
        const float t = static_cast<float>(i) / 23.0f;
        uint8_t r = 0, g = 0, b = 0;
        if (t < 0.25f) {
            // Blinding white-yellow crest
            const float u = t / 0.25f;
            r = 255;
            g = static_cast<uint8_t>(255 - u * 50);
            b = static_cast<uint8_t>(220 * (1.0f - u));
        } else if (t < 0.55f) {
            // Hot orange-gold to magenta
            const float u = (t - 0.25f) / 0.30f;
            r = static_cast<uint8_t>(255 - u * 30);
            g = static_cast<uint8_t>(205 * (1.0f - u) + 20 * u);
            b = static_cast<uint8_t>(u * 160);
        } else {
            // Magenta to deep neon violet
            const float u = (t - 0.55f) / 0.45f;
            r = static_cast<uint8_t>(225 * (1.0f - u) + 60 * u);
            g = static_cast<uint8_t>(20 * (1.0f - u));
            b = static_cast<uint8_t>(160 + u * 95);
        }
        m_canvas.set_palette_color(static_cast<uint8_t>(10 + i), neutrino::color(r, g, b));
    }
}

void dypp_effect::reset() {
    init_palette();
    m_scroll_pos = 0.0f;
    m_scroll_speed = 90.0f;
    m_time = 0.0f;
    m_amp1 = 28.0f;
    m_amp2 = 14.0f;
}

void dypp_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());
    m_time += dt_sec;

    // Advance horizontal text scroll
    m_scroll_pos += m_scroll_speed * dt_sec;

    // Starfield drift
    for (auto& s : m_stars) {
        s.x -= s.speed * dt_sec;
        if (s.x < 0.0f) s.x += static_cast<float>(screen_width);
    }

    // Interactive controls
    if (in.pressed(neutrino::key::up))   m_amp1 = std::min(45.0f, m_amp1 + 4.0f);
    if (in.pressed(neutrino::key::down)) m_amp1 = std::max(5.0f,  m_amp1 - 4.0f);

    if (in.held(neutrino::key::left))  m_scroll_speed = std::max(30.0f, m_scroll_speed - 40.0f * dt_sec);
    if (in.held(neutrino::key::right)) m_scroll_speed = std::min(220.0f, m_scroll_speed + 40.0f * dt_sec);

    if (in.pressed(neutrino::key::space)) {
        m_current_text_idx = (m_current_text_idx + 1) % m_messages.size();
        m_scroll_pos = 0.0f;
    }

    if (in.pressed(neutrino::key::r)) {
        m_scroll_pos = 0.0f;
        m_scroll_speed = 90.0f;
        m_amp1 = 28.0f;
        m_amp2 = 14.0f;
    }
}

void dypp_effect::render(const neutrino::rect& viewport) {
    // 1. Clear canvas and plot stars
    m_canvas.clear(0);

    for (const auto& s : m_stars) {
        m_canvas.draw_point(static_cast<int>(s.x), static_cast<int>(s.y), s.color);
    }

    const auto& msg = m_messages[m_current_text_idx];
    const auto& mask = m_masks[m_current_text_idx];
    const int total_pixel_width = static_cast<int>(msg.size() * 16); // 2x scaled character width (16 px)

    constexpr int glyph_scale_y = 3;  // 8x8 font scaled 3x vertically = 24 pixels tall ribbon
    constexpr int ribbon_height = 8 * glyph_scale_y;
    constexpr float mid_y = 100.0f;

    // 2. Render DYPP Sine Wave Ribbon per column
    for (int x = 0; x < screen_width; ++x) {
        // Compound harmonic vertical sine displacement
        const float fx = static_cast<float>(x);
        const float wave_y = mid_y
            + m_amp1 * std::sin(fx * 0.024f + m_time * 2.5f)
            + m_amp2 * std::cos(fx * 0.045f - m_time * 1.6f);

        const int col_y = static_cast<int>(wave_y - static_cast<float>(ribbon_height) * 0.5f);

        // The text's pixel column under this screen column (unscale 2x horizontally). The
        // trailing spaces are not in the mask: get() is false past its edge.
        const int global_x = (static_cast<int>(m_scroll_pos) + x) % total_pixel_width;
        const int text_x = global_x / 2;

        // Draw Ribbon Drop Shadow (shifted by +5, +5)
        for (int gy = 0; gy < 8; ++gy) {
            if (mask.get(text_x, gy)) {
                for (int sy = 0; sy < glyph_scale_y; ++sy) {
                    m_canvas.draw_point(x + 5, col_y + gy * glyph_scale_y + sy + 5, 6);
                }
            }
        }

        // Draw Ribbon Column with vertical gradient shading
        for (int gy = 0; gy < 8; ++gy) {
            if (mask.get(text_x, gy)) {
                for (int sy = 0; sy < glyph_scale_y; ++sy) {
                    const int ribbon_y_idx = gy * glyph_scale_y + sy;
                    const uint8_t color_idx = static_cast<uint8_t>(10 + ribbon_y_idx);
                    m_canvas.draw_point(x, col_y + ribbon_y_idx, color_idx);
                }
            }
        }
    }

    m_canvas.present(viewport);
}

namespace {
const registration card{{
    .number = 10,
    .name = "DYPP Sinus Scroller",
    .original_file = "SCR_DYPP.PAS (1994)",
    .author = "Bas van Gaalen",
    .math_formula = "y(x, t) = y_0 + A_1 · sin(k_1 x + ω_1 t) + A_2 · cos(k_2 x + ω_2 t)",
    .description = "Classic 90s sine wave text scroller with per-column vertical displacement and ribbon extrusion.",
    .controls_hint = "Up/Down: Amplitude | Left/Right: Scroll Speed | Space: Change Text | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<dypp_effect>();
    }}};
} // namespace

} // namespace demoscene
