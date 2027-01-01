#include "scrollers.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/scroll_text.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

// The program starts over on reaching the text's last character, which never shows
constexpr std::string_view chartest_text = "Howdy folks, this is a scrolltext...           ";

/**
 * @brief A text-mode scroller of the 8x8 ROM font, each pixel a cell wide and two rows tall, in
 *        white full blocks on the top 16 rows.
 *
 * Each retrace rows 0 to 15 of the 80x25 screen move a cell to the left, and the incoming glyph
 * column is written into column 79, each pixel on two rows: a full block where it is lit, a space
 * where not. Only the characters change; every cell keeps the white on black the screen was
 * cleared to.
 *
 * Port notes: CHARTEST by Bas van Gaalen, "one of the very firsts". It wrote the column, then moved
 * the rows as a retrace ended; here a retrace shows the rows moved and the next column written, as
 * the program had done both before the beam reached them. It starts its text over on reaching the
 * last character, a space it so never shows, and its cursor is off. R starts it again.
 */
class rom_font_block_scroller final : public text_screen_effect {
public:
    rom_font_block_scroller() : text_screen_effect(text_mode::vga_80x25) { start(); }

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
    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);
    unsigned char m_char = 0;           // the character coming in
    glyph_cursor m_column;              // its column being written
};

void rom_font_block_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text.restart();
    screen.clear(text_cell{' ', 0x0F});
    screen.set_cursor_visible(false);
    m_char = m_text.next();
    m_column.restart();
    write_column();
}

void rom_font_block_scroller::write_column() {
    // the attribute stays white on black: the screen is cleared to it, and the scroll moves it
    feed_cells(screen(), 0, 2, m_font, m_char, m_column.column(), text_cell{0xDB, 0x0F}, text_cell{' ', 0x0F});
}

void rom_font_block_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void rom_font_block_scroller::frame() {
    for (int row = 0; row < 16; ++row) {
        scroll_left(screen().row(row), 1);
    }
    if (m_column.advance()) {
        m_char = m_text.next();
    }
    write_column();
}

} // namespace

std::unique_ptr <effect_base> make_rom_font_block_scroller() {
    return std::make_unique <rom_font_block_scroller>();
}

} // namespace demoscene
