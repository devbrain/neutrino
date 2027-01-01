#include "coppers.hh"
#include "mix_bars.hh"
#include "GFXFX2_COPPER4_PAS.hh"
#include "../../geometry/sine_table.hh"
#include "../../runtime/turbo_pascal_real.hh"
#include "../../screen/copper_list.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/text_mode_canvas.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/// The first @p count lines of @p source, lines ending in CR LF, written as the CRT unit's writeln
/// writes them in @p attribute from the top left of a window of the screen's first @p rows rows:
/// a line wraps at column 80, and one that ends on the window's last row scrolls it up a row,
/// the new row blank in @p attribute. The cursor is left where the last line left it.
void write_lines(text_mode_canvas& screen, std::span <const std::uint8_t> source, int count, int rows,
                 std::uint8_t attribute) {
    int column = 0;
    int row = 0;
    const auto next_row = [&] {
        column = 0;
        if (row < rows - 1) {
            ++row;
            return;
        }
        for (int r = 1; r < rows; ++r) {
            std::ranges::copy(screen.row(r), screen.row(r - 1).begin());
        }
        std::ranges::fill(screen.row(rows - 1), text_cell{' ', attribute});
    };
    std::size_t at = 0;
    for (int line = 0; line < count && at < source.size(); ++line) {
        for (; at < source.size() && source[at] != '\r' && source[at] != '\n'; ++at) {
            screen.cell(column, row) = text_cell{source[at], attribute};
            if (++column == text_mode_canvas::columns) {
                next_row();
            }
        }
        at += at + 1 < source.size() && source[at] == '\r' && source[at + 1] == '\n' ? 2 : 1;
        next_row();
    }
    screen.set_cursor_location(row * text_mode_canvas::columns + column);
}

/**
 * @brief Two copper lists at once: DAC entry 0, the background, and entry 1, the text's colour,
 *        both set on every scanline, so copper bars run behind the text and a rainbow down it.
 *
 * The screen is 80x50 text, mode 3 with the 8x8 font, and the first 49 lines of the program's own
 * source are written on it in colour 1. Entry 0 gets COPPER5's bars each frame: a table of a red,
 * a green and a blue byte a scanline, cleared whole, each bar 64 lines rising from 0 to 63 and 64
 * falling back in its own channel, the three 25 steps apart on tops[t] = 100 + 100·sin(2πt/255),
 * their colours adding where they overlap. Entry 1 gets a rainbow worked out once: line i's red,
 * green and blue are 32 + trunc(31·sin(kπi/175)), k = 1, 2, 3. From the vertical retrace on, both
 * entries are set for each of 350 scanlines as the beam draws them.
 *
 * Port notes: GFXFX2's COPPER4 by Bas van Gaalen (1995), his "multiple copper". The rainbow is
 * worked out in Turbo Pascal's software Reals. The CRT unit's window keeps the 25 rows of the
 * screen it started on, so the lines scroll up in the top 25 rows, leaving the last 24 over a
 * blank row with the cursor, and the rest of the screen as the mode cleared it. It writes both
 * entries of a line in the horizontal retrace after it, as COPPER5 writes its blue, so a line
 * shows from the scanline after it on; the first frame's scanline 0 shows the BIOS's colours.
 */
class text_copper final : public text_screen_effect {
public:
    text_copper();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "line tops[t + 25n] + i: channel n = i, then 63 - i; text line i: 32 + 31·sin(kπi/175), k = 1, 2, 3";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "COPPER4 (1995): COPPER5's bars behind the program's own source in 80x50 text, the text in a "
               "rainbow of three sines, both set on each scanline.";
    }

private:
    void frame() override;
    static constexpr int scanlines = 350;   // the scanlines it sets
    static constexpr int step = 25;         // the bars' distance on the sine
    static constexpr int bars = 3;

    std::array <std::uint8_t, 3 * scanlines> m_line_colors{};
    std::array <int, 256> m_tops{};
    std::array <int, bars> m_bar_places{};
    copper_list m_copper{screen(), 0, scanlines, 2};
};

text_copper::text_copper()
    : text_screen_effect(text_mode::vga_80x50) {
    namespace tp = turbo_pascal;
    const double pi = tp::software_real(std::numbers::pi);
    const auto level = [](double wave) { return 32 + static_cast <int>(std::trunc(tp::software_product(31, wave))); };
    const auto wave = [](double turn, int k) {
        return tp::software_sin(tp::software_ratio(k == 1 ? turn : tp::software_product(turn, k), scanlines / 2));
    };
    const std::span <dac_color> rainbow = m_copper.lines(1);
    for (std::size_t i = 0; i < rainbow.size(); ++i) {
        const double turn = tp::software_product(static_cast <double>(i), pi);
        rainbow[i] = dac_color(level(wave(turn, 1)), level(wave(turn, 2)), level(wave(turn, 3)));
    }
    fill_sine_table(m_tops, {.amplitude = 100, .offset = 100, .period = 255});
    for (int i = 0; i < bars; ++i) {
        m_bar_places[static_cast <std::size_t>(i)] = step * i;
    }
    write_lines(screen(), assets::GFXFX2_COPPER4_PAS_data(), 49, 25, 0x01);
}

void text_copper::frame() {
    m_line_colors.fill(0);
    draw_mix_bars(m_line_colors, m_tops, m_bar_places, {.half = 64, .rise = 1});
    show_mix_table(m_line_colors, m_copper.lines(0));
    m_copper.finish_frame();
}

} // namespace

std::unique_ptr <effect_base> make_text_copper() {
    return std::make_unique <text_copper>();
}

} // namespace demoscene
