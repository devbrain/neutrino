#include "dypps.hh"
#include "../../raster/scroll.hh"
#include "../../runtime/pascal_program.hh"
#include "../../text/scroll_text.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A scroller at twice the font's size: each retrace the next column of the character is
 *        drawn two pixels wide at the right edge, and the text's lines move two pixels left.
 *
 * The 8x8 font's rows are drawn two lines each on the 16 lines from 184, the lines striped blue,
 * light blue and cyan, so the stripes stay put while the letters pass through them. After a
 * character's 8 columns the text's next character comes in.
 *
 * Port notes: GRAPHSCR.PAS by Bas van Gaalen, his "first assembler try-outs". It writes each of
 * the font's rows on two lines, the second write one line down, so the text's top line keeps its
 * colour and the ones below show the colour of the line above them; the seventeenth line is
 * below the screen. Its move runs on past the screen's end and, through the segment's wrap, over
 * the screen's top lines, which hold nothing, so here only the text's lines move. It starts its
 * text again one short of the end, so the last character, a space, never shows.
 */
class word_scroll final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "line 184 + i: Color[max(i - 1, 0)] where bit c of font[ch][max(i - 1, 0) div 2], x ← x - 2";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "GRAPHSCR: the 8x8 font scrolled at twice its size in rows of blue and cyan, 2 pixels a retrace.";
    }

private:
    static constexpr std::string_view text = "Tell me what you think about your situation... Complication... "
                                             "Aggravation... Is getting to you!      ";
    static constexpr int top = 23 * 8;

    retrace_task run() override;

    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);
};

// The text-mode colours blue, light blue and cyan, as palette indices
constexpr std::array <std::uint8_t, 16> colors{1, 9, 1, 9, 9, 3, 9, 3, 3, 9, 3, 9, 9, 1, 9, 1};

retrace_task word_scroll::run() {
    set_mode_13h();
    // a word: the last two columns of the line
    const auto put_word = [this](int line, std::uint8_t c) {
        screen().draw_point(screen_width - 2, line, c);
        screen().draw_point(screen_width - 1, line, c);
    };
    const std::span <std::uint8_t> pixels = screen().pixels();
    scroll_text scroll(text, last_character::hidden);
    do {
        const unsigned char c = scroll.next();
        for (int column = 0; column < 8; ++column) {
            for (int i = 15; i >= 0; --i) {
                const bool on = m_font.lit(c, i / 2, column);
                const std::uint8_t shown = on ? colors[static_cast <std::size_t>(i)] : std::uint8_t{0};
                put_word(top + i, shown);
                put_word(top + 1 + i, shown);
            }
            co_await wait_retrace();
            scroll_left(pixels.subspan(static_cast <std::size_t>(top * screen_width)), 2);
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_word_scroll() {
    return std::make_unique <word_scroll>();
}

} // namespace demoscene
