#include "dypps.hh"
#include "../../runtime/bas_program.hh"
#include "../../text/text_mode_canvas.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief GRAPHSCR by Bas van Gaalen, his "first assembler try-outs": a scroll of the BIOS's
 *        8x8 font at twice its size along the screen's foot, in rows of blue, light blue and
 *        cyan, 2 pixels a retrace.
 *
 * Each retrace it draws the next column of the character at the right edge, a word of two
 * pixels, then moves the text's lines a word to the left. It writes each of the font's rows on
 * two lines, the second write one line down, so the text's top line keeps its colour and the
 * ones below show the colour of the line above them; the seventeenth line is below the screen.
 * Its copy runs on past the screen's end and, through the segment's wrap, over the screen's top
 * lines, which hold nothing, so here only the text's lines move. Its text's last character, a
 * space, is never shown: it starts again one short of the end.
 */
class word_scroll final : public bas_program {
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

    std::vector <std::uint8_t> m_font = rom_font(text_mode::vga_80x50);
};

// The text-mode colours blue, light blue and cyan, as palette indices
constexpr std::array <std::uint8_t, 16> colors{1, 9, 1, 9, 9, 3, 9, 3, 3, 9, 3, 9, 9, 1, 9, 1};

retrace_task word_scroll::run() {
    set_mode_13h();
    const std::span <std::uint8_t> pixels = screen().pixels();
    const auto put_word = [&](int line, std::uint8_t c) {
        if (line < screen_height) {
            const auto at = static_cast <std::size_t>(line * screen_width + 318);
            pixels[at] = c;
            pixels[at + 1] = c;
        }
    };
    std::size_t pos = 0;
    do {
        const auto glyph = static_cast <std::size_t>(static_cast <unsigned char>(text[pos])) * 8;
        for (int column = 0; column < 8; ++column) {
            for (int i = 15; i >= 0; --i) {
                const bool on = ((m_font[glyph + static_cast <std::size_t>(i / 2)] << column) & 128) != 0;
                const std::uint8_t c = on ? colors[static_cast <std::size_t>(i)] : std::uint8_t{0};
                put_word(top + i, c);
                put_word(top + 1 + i, c);
            }
            co_await wait_retrace();
            const auto begin = pixels.begin() + top * screen_width;
            std::copy(begin + 2, pixels.end(), begin);
        }
        if (++pos == text.size() - 1) {     // the text's last character never shows
            pos = 0;
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_word_scroll() {
    return std::make_unique <word_scroll>();
}

} // namespace demoscene
