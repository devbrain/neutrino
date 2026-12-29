#include "scrollers.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/scroll_text.hh"

#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

// The program starts over on reaching the text's last character, which never shows
constexpr std::string_view chartest_text = "Howdy folks, this is a scrolltext...           ";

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
    chartest_scroller() : text_screen_effect(text_mode::vga_80x25) { start(); }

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

    scroll_text m_text{chartest_text, last_character::hidden};
    rom_glyphs m_rom = rom_glyphs::of(neutrino::bios_font::cga_8x8);
    unsigned char m_char = 0;           // the character coming in
    glyph_cursor m_column;              // its column being written
};

void chartest_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text.restart();
    screen.clear(text_cell{' ', 0x0F});
    screen.set_cursor_visible(false);
    m_char = m_text.next();
    m_column.restart();
    write_column();
}

void chartest_scroller::write_column() {
    // the attribute stays white on black: the screen is cleared to it, and the scroll moves it
    feed_cells(screen(), 0, 2, m_rom, m_char, m_column.column(), text_cell{0xDB, 0x0F}, text_cell{' ', 0x0F});
}

void chartest_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void chartest_scroller::frame() {
    for (int row = 0; row < 16; ++row) {
        scroll_left(screen().row(row), 1);
    }
    if (m_column.advance()) {
        m_char = m_text.next();
    }
    write_column();
}

} // namespace

std::unique_ptr <effect_base> make_chartest_scroller() {
    return std::make_unique <chartest_scroller>();
}

} // namespace demoscene
