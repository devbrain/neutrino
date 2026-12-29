#include "text_scrolling.hh"
#include "../../screen/screen_effect.hh"
#include "scrollers.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief CHARTEST by Bas van Gaalen, "one of the very firsts": the 8x8 ROM font at a cell wide
 *        and two rows tall a pixel, white blocks on the top 16 rows of 80x25, a cell a retrace.
 *
 * The program writes the incoming font column into the last cells of rows 0 to 15, then, as a
 * retrace ends, moves those rows a cell to the left; it writes only the characters, so every
 * cell keeps clrscr's white. Here a retrace shows the rows moved and the next column written,
 * as the program has done both before the beam reaches them. It goes round its text from the
 * start again on reaching the last character, a space it so never shows; its cursor is off.
 * The program ran until a key; R starts it again.
 */
class chartest_scroller final : public text_screen_effect {
public:
    chartest_scroller() : text_screen_effect(text_mode::vga_80x25), m_rom(rom_font(text_mode::vga_80x50)) { start(); }

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "cells(79, 2y..2y+1) = rom8[c][y] bit (7 - i) ? 219 : 32, rows 0..15 a cell left a retrace";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "CHARTEST: the 8x8 ROM font at 1x2 cells a pixel, white blocks scrolled a cell a retrace in 80x25.";
    }

private:
    void start();
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void write_column();

    std::size_t m_text = 0;             // the next character of the scroll text
    std::vector <std::uint8_t> m_rom;   // the 8x8 ROM font the text is read from
    int m_char = 0;                     // the character coming in
    int m_column = 0;                   // its column being written
};

// Without the text's last character: the program starts over on reaching it
constexpr std::string_view chartest_text = "Howdy folks, this is a scrolltext...          ";

void chartest_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text = 0;
    screen.clear(text_cell{' ', 0x0F});
    screen.set_cursor_visible(false);
    m_char = next_char(chartest_text, m_text);
    m_column = 0;
    write_column();
}

void chartest_scroller::write_column() {
    for (int i = 0; i < 16; i += 2) {
        const bool lit = (m_rom[static_cast <std::size_t>(m_char * 8 + i / 2)] << m_column) & 0x80;
        const auto c = static_cast <std::uint8_t>(lit ? 0xDB : ' ');
        screen().cell(text_mode_canvas::columns - 1, i).character = c;
        screen().cell(text_mode_canvas::columns - 1, i + 1).character = c;
    }
}

void chartest_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void chartest_scroller::frame() {
    for (int row = 0; row < 16; ++row) {
        shift_left(screen(), row, 1);
    }
    if (++m_column == 8) {
        m_char = next_char(chartest_text, m_text);
        m_column = 0;
    }
    write_column();
}

} // namespace

std::unique_ptr <effect_base> make_chartest_scroller() {
    return std::make_unique <chartest_scroller>();
}

} // namespace demoscene
