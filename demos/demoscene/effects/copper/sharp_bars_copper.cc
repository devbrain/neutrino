#include "coppers.hh"
#include "mix_bars.hh"
#include "../../geometry/sine_table.hh"
#include "../../screen/copper_list.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/text_mode_canvas.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Colour-mix copper bars again: a red, a green and a blue bar on one sine, steeper and
 *        closer together than COPPER5's, set in DAC entry 0 on each of 360 scanlines.
 *
 * Each frame the program clears its table of a red, a green and a blue byte a scanline and
 * writes each bar into its own channel: 32 lines rising by 2 from 0 to 62, then 32 falling by 2
 * from 63. The bars sit 15 steps apart on tops[t] = 148 + 148·sin(2πt/255) and move a step a
 * frame; where they overlap their colours add. From the vertical retrace on, each scanline's
 * bytes go to entry 0 as the beam draws the screen; as the whole table is cleared, there are no
 * grey lines.
 *
 * Port notes: GFXFX2's COPPER3 by Bas van Gaalen (1995), his "real-time color-mix-copper" again.
 * These are its constants for fast computers, the ones it is shipped with; without them it sets
 * 250 scanlines under a sine of 93. A line's blue goes in the horizontal retrace after it, as
 * COPPER5's does, so a line shows from the next scanline on.
 */
class sharp_bars_copper final : public text_screen_effect {
public:
    sharp_bars_copper();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "line tops[t + 15n] + i: channel n = 2i, then 63 - 2i; tops[t] = 148 + 148·sin(2πt/255)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "COPPER3 (1995): COPPER5's three bars, steeper, 15 steps apart on a taller sine, on 360 "
               "scanlines of DAC entry 0.";
    }

private:
    void frame() override;
    static constexpr int scanlines = 360;   // the scanlines it sets
    static constexpr int step = 15;         // the bars' distance on the sine
    static constexpr int bars = 3;

    std::array <std::uint8_t, 3 * scanlines> m_line_colors{};
    std::array <int, 256> m_tops{};
    std::array <int, bars> m_bar_places{};
    copper_list m_copper{screen(), 0, scanlines};
};

sharp_bars_copper::sharp_bars_copper()
    : text_screen_effect(text_mode::vga_80x25) {
    for (int i = 0; i < bars; ++i) {
        m_bar_places[static_cast <std::size_t>(i)] = step * i;
    }
    fill_sine_table(m_tops, {.amplitude = 148, .offset = 148, .period = 255});
}

void sharp_bars_copper::frame() {
    m_line_colors.fill(0);
    draw_mix_bars(m_line_colors, m_tops, m_bar_places, {.half = 32, .rise = 2});
    show_mix_table(m_line_colors, m_copper.lines());
    m_copper.finish_frame();
}

} // namespace

std::unique_ptr <effect_base> make_sharp_bars_copper() {
    return std::make_unique <sharp_bars_copper>();
}

} // namespace demoscene
