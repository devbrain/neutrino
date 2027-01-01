#include "scrollers.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/scroll_text.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

constexpr std::string_view big_text = " Large enough?   ";

/**
 * @brief A coarse text-mode scroller of giant letters: each pixel of the 8x16 ROM font drawn as a
 *        block of 5x3 grey full-block cells.
 *
 * Each retrace the top 48 rows of the 80x50 screen move a cell to the left and column 79 gets the
 * incoming glyph column, each of its 16 pixels on three rows: a grey full block where it is lit, a
 * black space where not. A glyph column stays five retraces, so a pixel is five cells wide.
 *
 * Port notes: BIGSCROL by Bas van Gaalen (1994). It copied a screen of its own, zeros but for the
 * letters, over the shown one, so the screen starts as zeros and the cursor, left at the top left,
 * is black on black or grey on a grey block. R starts it again.
 */
class big_scroller final : public text_screen_effect {
public:
    big_scroller() : text_screen_effect(text_mode::vga_80x50) { start(); }

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "cell(79, 3y+j) = rom16[c][y] bit x ? 219 : 32, each font column 5 retraces";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "BIGSCROL: the 8x16 ROM font blown up to 5x3 grey block cells a pixel, a cell a retrace in 80x50.";
    }

private:
    static constexpr int rows_per_dot = 3;        // rows a font pixel is tall
    static constexpr int cells_per_column = 5;    // retraces, and so cells, a font column stays

    void start();
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    scroll_text m_text{big_text};
    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::vga_8x16);
    unsigned char m_char = 0;                   // the character coming in
    glyph_cursor m_column{8, cells_per_column}; // its column coming in
};

void big_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text.restart();
    screen.clear(text_cell{0, 0x00});
    m_char = m_text.next();
    m_column.restart();
}

void big_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void big_scroller::frame() {
    for (int row = 0; row < 16 * rows_per_dot; ++row) {
        scroll_left(screen().row(row), 1);
    }
    // memw 2011 or 32: the block in grey, or a space in black
    feed_cells(screen(), 0, rows_per_dot, m_font, m_char, m_column.column(), text_cell{0xDB, 0x07},
               text_cell{' ', 0x00});
    if (m_column.advance()) {
        m_char = m_text.next();
    }
}

} // namespace

std::unique_ptr <effect_base> make_big_scroller() {
    return std::make_unique <big_scroller>();
}

} // namespace demoscene
