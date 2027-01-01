#include "coppers.hh"
#include "mix_bars.hh"
#include "../../geometry/sine_table.hh"
#include "../../screen/copper_list.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/text_mode_canvas.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Copper bars: the colour of DAC entry 0, the text screen's background and border, set
 *        anew on every scanline, here a red, a green and a blue bar on one sine that mix where
 *        they cross.
 *
 * The program keeps a red, a green and a blue byte for each of 350 scanlines. Each frame it
 * clears them, all but a grey line at the top and one at the bottom, and writes each bar into its
 * own channel from line tops[place] down: 64 lines rising from 0 to 63, then 64 falling back. The
 * bars sit 25 steps apart on tops[t] = 112 + 105·sin(2πt/255) and move a step a frame. A bar
 * writes only its channel, so where two overlap their colours add: red and green give yellow, all
 * three white. From the vertical retrace on, each scanline's bytes go to entry 0 as the beam
 * draws the screen, so the bars appear without a pixel drawn.
 *
 * Port notes: COPPER5 by Bas van Gaalen (1994), his "real-time color-mix-copper". The DAC takes
 * an entry's colour at its third write, and a line's red and green are written before the line,
 * its blue in the horizontal retrace after it, so a line's colour shows from the next scanline
 * on, the last one's to the screen's end and on the next frame's first.
 */
class color_mix_copper final : public text_screen_effect {
public:
    color_mix_copper();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "line tops[t + 25n] + i: channel n = i, then 63 - i; tops[t] = 112 + 105·sin(2πt/255)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "COPPER5: a red, a green and a blue bar 25 steps apart on one sine, written to DAC entry 0 "
               "on each scanline, mixing where they cross.";
    }

private:
    void frame() override;
    static constexpr int scanlines = 350;   // the scanlines it sets
    static constexpr int step = 25;         // the bars' distance on the sine
    static constexpr int bars = 3;

    void movebars();

    std::array <std::uint8_t, 3 * scanlines> m_line_colors{};
    std::array <int, 256> m_tops{};
    std::array <int, bars> m_bar_places{};
    copper_list m_copper{screen(), 0, scanlines};
};

color_mix_copper::color_mix_copper()
    : text_screen_effect(text_mode::vga_80x25) {
    for (int i = 0; i < bars; ++i) {
        m_bar_places[static_cast <std::size_t>(i)] = step * i;
    }
    m_line_colors[3 * scanlines - 6] = 50;
    m_line_colors[3 * scanlines - 5] = 50;
    m_line_colors[3 * scanlines - 4] = 50;
    m_line_colors[3] = 50;
    m_line_colors[4] = 50;
    m_line_colors[5] = 50;
    fill_sine_table(m_tops, {.amplitude = 105, .offset = 112, .period = 255});
    show_mix_table(m_line_colors, m_copper.lines());
}

void color_mix_copper::movebars() {
    // Clears lines 2 to 346 and line 347's red and green: the grey lines stay, the rest was black.
    std::fill(m_line_colors.begin() + 6, m_line_colors.begin() + 6 + (3 * scanlines - 13), std::uint8_t{0});
    draw_mix_bars(m_line_colors, m_tops, m_bar_places, {.half = 64, .rise = 1});
}

void color_mix_copper::frame() {
    movebars();
    show_mix_table(m_line_colors, m_copper.lines());
    m_copper.finish_frame();
}

} // namespace

std::unique_ptr <effect_base> make_color_mix_copper() {
    return std::make_unique <color_mix_copper>();
}

} // namespace demoscene
