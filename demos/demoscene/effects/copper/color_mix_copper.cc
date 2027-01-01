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
 * @brief COPPER5 by Bas van Gaalen (1994), his "real-time color-mix-copper": three bars, red,
 *        green and blue, rise and fall on a sine, and mix where they cross.
 *
 * It keeps the text mode DOS left and rewrites DAC entry 0, the background and border colour,
 * on each of 350 scanlines from the vertical retrace: a bar is its channel's ramp, 64 scanlines
 * up and 64 down, with a grey line above the bars and one below. The DAC takes an entry's colour
 * at its third write: a line's red and green are written before the line, its blue in the
 * horizontal retrace after it, so the entry changes there, and a line's colour shows from the
 * next scanline on, the last's to the screen's end and the next frame's first. COPPER6, for slow
 * systems, is the same loop on 300 scanlines with a smaller sine, 86 + round(86 sin), and clears
 * all its lines each frame, so it has no grey lines. The text DOS left on the screen is not
 * known: the screen shows clear, as after CLS, the cursor blinking at its top left.
 */
class color_mix_copper final : public text_screen_effect {
public:
    color_mix_copper();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "line stab[t + 25n] + i: channel n = i, then 63 - i; stab[t] = 112 + 105·sin(2πt/255)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "COPPER5: a red, a green and a blue bar 25 steps apart on one sine, written to DAC entry 0 "
               "on each scanline, mixing where they cross.";
    }

private:
    void frame() override;
    static constexpr int size = 350;        // the scanlines it sets
    static constexpr int step = 25;         // the bars' distance on the sine
    static constexpr int bars = 3;

    void movebars();

    std::array <std::uint8_t, 3 * size> m_pal{};
    std::array <int, 256> m_stab{};
    std::array <int, bars> m_bartab{};
    copper_list m_copper{screen(), 0, size};
};

color_mix_copper::color_mix_copper()
    : text_screen_effect(text_mode::vga_80x25) {
    for (int i = 0; i < bars; ++i) {
        m_bartab[static_cast <std::size_t>(i)] = step * i;
    }
    m_pal[3 * size - 6] = 50;
    m_pal[3 * size - 5] = 50;
    m_pal[3 * size - 4] = 50;
    m_pal[3] = 50;
    m_pal[4] = 50;
    m_pal[5] = 50;
    fill_sine_table(m_stab, {.amplitude = 105, .offset = 112, .period = 255});
    show_mix_table(m_pal, m_copper.lines());
}

void color_mix_copper::movebars() {
    // Clears lines 2 to 346 and line 347's red and green: the grey lines stay, the rest was black.
    std::fill(m_pal.begin() + 6, m_pal.begin() + 6 + (3 * size - 13), std::uint8_t{0});
    draw_mix_bars(m_pal, m_stab, m_bartab, {.half = 64, .rise = 1});
}

void color_mix_copper::frame() {
    movebars();
    show_mix_table(m_pal, m_copper.lines());
    m_copper.finish_frame();
}

} // namespace

std::unique_ptr <effect_base> make_color_mix_copper() {
    return std::make_unique <color_mix_copper>();
}

} // namespace demoscene
