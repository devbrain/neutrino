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
 * @brief GFXFX2's COPPER3 by Bas van Gaalen (1995), his "real-time color-mix-copper" again:
 *        COPPER5's red, green and blue bars, each 32 steps of 2 up and 32 down, 15 steps apart
 *        on a sine of 148, on 360 scanlines.
 *
 * It keeps the text mode DOS left and rewrites DAC entry 0 on each of 360 scanlines from the
 * vertical retrace, its table cleared whole each frame, so it has no grey lines; a line's blue
 * goes in the horizontal retrace after it, as COPPER5's does. These are its constants for fast
 * computers, the ones it is shipped with; without them it sets 250 scanlines under a sine of
 * 93. The text DOS left on the screen is not known: the screen shows clear, as after CLS, the
 * cursor blinking at its top left. The program ran until a key; here it runs until the card is
 * left.
 */
class sharp_bars_copper final : public text_screen_effect {
public:
    sharp_bars_copper();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "line stab[t + 15n] + i: channel n = 2i, then 63 - 2i; stab[t] = 148 + 148·sin(2πt/255)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "COPPER3 (1995): COPPER5's three bars, steeper, 15 steps apart on a taller sine, on 360 "
               "scanlines of DAC entry 0.";
    }

private:
    void frame() override;
    static constexpr int size = 360;        // the scanlines it sets
    static constexpr int step = 15;         // the bars' distance on the sine
    static constexpr int bars = 3;

    std::array <std::uint8_t, 3 * size> m_pal{};
    std::array <int, 256> m_stab{};
    std::array <int, bars> m_bartab{};
    copper_list m_copper{screen(), 0, size};
};

sharp_bars_copper::sharp_bars_copper()
    : text_screen_effect(text_mode::vga_80x25) {
    for (int i = 0; i < bars; ++i) {
        m_bartab[static_cast <std::size_t>(i)] = step * i;
    }
    fill_sine_table(m_stab, {.amplitude = 148, .offset = 148, .period = 255});
}

void sharp_bars_copper::frame() {
    m_pal.fill(0);
    draw_mix_bars(m_pal, m_stab, m_bartab, {.half = 32, .rise = 2});
    show_mix_table(m_pal, m_copper.lines());
    m_copper.finish_frame();
}

} // namespace

std::unique_ptr <effect_base> make_sharp_bars_copper() {
    return std::make_unique <sharp_bars_copper>();
}

} // namespace demoscene
