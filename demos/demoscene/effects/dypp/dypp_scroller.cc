#include "dypps.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/themes.hh"
#include "../../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>

#include <euler/coordinates/point2.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own, not a port: a reconstruction of the classic DOS/Amiga DYPP Sinus Scroller (SCR_DYPP.PAS).
 *
 * Demonstrates:
 * - Different-Y-Pixel-Position (DYPP) column displacement along compound sine waves.
 * - Dynamic 8x8 BIOS font glyph rasterization and horizontal smooth pixel scrolling.
 * - 3D shaded ribbon extrusion with drop shadow and multi-gradient color ramps.
 * - Interactive wave harmonics, amplitude modulation, and text message switching.
 */
class dypp_effect final : public canvas_effect {
public:
    dypp_effect();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "y(x, t) = y_0 + A_1 · sin(k_1 x + ω_1 t) + A_2 · cos(k_2 x + ω_2 t)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SCR_DYPP: classic 90s sine wave text scroller with per-column vertical displacement and ribbon "
               "extrusion.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    /// The current message's width in screen pixels: each 8 px character drawn 2x wide, 16 px.
    [[nodiscard]] int text_pixel_width() const noexcept {
        return static_cast <int>(m_messages[m_current_text_idx].size() * 16);
    }

    float m_scroll_pos = 0.0f;
    float m_scroll_speed = 90.0f;
    float m_amp1 = 28.0f;
    float m_amp2 = 14.0f;

    std::size_t m_current_text_idx = 0;
    std::vector <std::string> m_messages;
    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    std::vector <neutrino::bitmask> m_masks; // each message's pixels, 1x

    struct star {
        euler::point2 <float> pos;
        float speed; // pixels a second to the left
        std::uint8_t color;
    };
    std::vector <star> m_stars;
};

} // namespace

dypp_effect::dypp_effect() {
    m_messages = {
        "THIS THING IS CALLED A DYPP: DIFFERENT-Y-PIXEL-POSITION... UH HUH HUH HUH M... "
        "HEY BEAVIS, YOU SAID 'PIXEL'!           ",
        "GREETINGS TO ALL DEMOMAKERS! NEUTRINO RECONSTRUCTION OF BAS VAN GAALEN'S 1994 DOS DEMOS!           ",
        "COMPOUND SINE WAVES + 256 VGA PALETTE + 8x8 BIOS FONT = THE 90s DEMOSCENE MAGIC!           "
    };
    for (const auto& msg : m_messages) {
        m_masks.push_back(neutrino::text_mask(msg, m_font));
    }

    // Initialize 60 starry backdrop particles
    for (int i = 0; i < 60; ++i) {
        const float sx = static_cast <float>((i * 73 + 19) % screen_width);
        const float sy = static_cast <float>((i * 47 + 11) % screen_height);
        const float spd = 20.0f + static_cast <float>((i % 3) * 25);
        const std::uint8_t col = static_cast <std::uint8_t>(1 + (i % 5));
        m_stars.push_back({{sx, sy}, spd, col});
    }

    reset();
}

void dypp_effect::init_palette() {
    // 0: Deep space background
    canvas().set_palette_color(0, neutrino::color(4, 4, 12));

    // 1..5: Star brightness levels
    canvas().set_palette_color(1, neutrino::color(40, 40, 70));
    canvas().set_palette_color(2, neutrino::color(80, 90, 130));
    canvas().set_palette_color(3, neutrino::color(140, 150, 190));
    canvas().set_palette_color(4, neutrino::color(200, 210, 240));
    canvas().set_palette_color(5, neutrino::color(255, 255, 255));

    // 6: Ribbon shadow
    canvas().set_palette_color(6, neutrino::color(12, 10, 25));

    // 10..33: 24-level vertical ribbon gradient (Crest specular to deep violet base): blinding white-yellow crest,
    // hot orange-gold to magenta, magenta to deep neon violet. The knees a quarter and 55% of the way fall
    // between entries 15 and 16 and between 22 and 23.
    set_palette_gradient(canvas(), {{10, {255, 255, 220}}, {15, {255, 212, 29}}, {16, {254, 198, 6}},
                                    {22, {228, 37, 145}}, {23, {219, 19, 163}}, {33, {60, 0, 255}}});
}

void dypp_effect::reset() {
    init_palette();
    m_scroll_pos = 0.0f;
    m_scroll_speed = 90.0f;
    reset_time();
    m_amp1 = 28.0f;
    m_amp2 = 14.0f;
}

void dypp_effect::step(float delta, const neutrino::input_snapshot& in) {
    // Advance horizontal text scroll, which the text's own width wraps
    m_scroll_pos = euler::mod(m_scroll_pos + m_scroll_speed * delta, static_cast <float>(text_pixel_width()));

    // Starfield drift
    for (auto& s : m_stars) {
        s.pos.x = euler::mod(s.pos.x - s.speed * delta, static_cast <float>(screen_width));
    }

    // Interactive controls
    if (in.pressed(neutrino::key::up))   m_amp1 = euler::min(45.0f, m_amp1 + 4.0f);
    if (in.pressed(neutrino::key::down)) m_amp1 = euler::max(5.0f,  m_amp1 - 4.0f);

    m_scroll_speed = euler::clamp(
        m_scroll_speed + 40.0f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), 30.0f, 220.0f);

    if (in.pressed(neutrino::key::t)) {
        m_current_text_idx = cycle(m_current_text_idx, m_messages.size());
        m_scroll_pos = 0.0f;
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void dypp_effect::draw() {
    // 1. Clear canvas and plot stars
    canvas().clear(0);

    for (const auto& s : m_stars) {
        canvas().draw_point(static_cast <int>(s.pos.x), static_cast <int>(s.pos.y), s.color);
    }

    const auto& mask = m_masks[m_current_text_idx];
    const int total_pixel_width = text_pixel_width();

    constexpr int glyph_scale_y = 3;  // 8x8 font scaled 3x vertically = 24 pixels tall ribbon
    constexpr int ribbon_height = 8 * glyph_scale_y;
    constexpr float mid_y = 100.0f;

    // 2. Render DYPP Sine Wave Ribbon per column
    for (int x = 0; x < screen_width; ++x) {
        // Compound harmonic vertical sine displacement
        const float fx = static_cast <float>(x);
        const float wave_y = mid_y
            + m_amp1 * euler::sin(fx * 0.024f + time() * 2.5f)
            + m_amp2 * euler::cos(fx * 0.045f - time() * 1.6f);

        const int col_y = static_cast <int>(wave_y - static_cast <float>(ribbon_height) * 0.5f);

        // The text's pixel column under this screen column (unscale 2x horizontally). The
        // trailing spaces are not in the mask: get() is false past its edge.
        const int global_x = (static_cast <int>(m_scroll_pos) + x) % total_pixel_width;
        const int text_x = global_x / 2;

        // Draw Ribbon Drop Shadow (shifted by +5, +5)
        for (int gy = 0; gy < 8; ++gy) {
            if (mask.get(text_x, gy)) {
                for (int sy = 0; sy < glyph_scale_y; ++sy) {
                    canvas().draw_point(x + 5, col_y + gy * glyph_scale_y + sy + 5, 6);
                }
            }
        }

        // Draw Ribbon Column with vertical gradient shading
        for (int gy = 0; gy < 8; ++gy) {
            if (mask.get(text_x, gy)) {
                for (int sy = 0; sy < glyph_scale_y; ++sy) {
                    const int ribbon_y_idx = gy * glyph_scale_y + sy;
                    const std::uint8_t color_idx = static_cast <std::uint8_t>(10 + ribbon_y_idx);
                    canvas().draw_point(x, col_y + ribbon_y_idx, color_idx);
                }
            }
        }
    }
}

std::unique_ptr <effect_base> make_dypp_scroller() {
    return std::make_unique <dypp_effect>();
}

} // namespace demoscene
