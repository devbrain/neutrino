#include "scrollers.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/scroll_text.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

constexpr std::string_view huge_text = "Large and bright enough?   ";

/**
 * @brief A coarse text-mode scroller of giant letters: each pixel of the 8x16 ROM font drawn as a
 *        block of 4x3 full-block cells.
 *
 * Each retrace the top 48 rows of the 80x50 screen move a cell to the left, and column 79 gets the
 * incoming glyph column: each of its 16 pixels on three rows, a green full block where it is lit
 * and a blank where not. Each glyph column comes in on four retraces in a row, so a pixel is four
 * cells wide.
 *
 * Port notes: SCR_HUGE by Bas van Gaalen (1994). R starts it again.
 */
class huge_scroller final : public text_screen_effect {
public:
    huge_scroller() : text_screen_effect(text_mode::vga_80x50) { start(); }

    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    void start();
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    scroll_text m_text{huge_text};
    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::vga_8x16);
    unsigned char m_char = 0;           // the character coming in
    glyph_cursor m_column{8, 4};        // its column coming in: each of the 8 stays 4 retraces
};

void huge_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text.restart();
    m_char = m_text.next();
    m_column.restart();
    // SCR_HUGE copies a screen cleared to zeros over memory every retrace: the cursor, left at
    // address 0, lights black there, or green on a green block.
    screen.clear(text_cell{0, 0x00});
}

void huge_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void huge_scroller::frame() {
    // A font pixel is 4x3 cells.
    for (int row = 0; row < 48; ++row) {
        scroll_left(screen().row(row), 1);
    }
    feed_cells(screen(), 0, 3, m_font, m_char, m_column.column(), text_cell{0xDB, 0x0A}, text_cell{' ', 0x00});
    if (m_column.advance()) {
        m_char = m_text.next();
    }
}

std::string_view huge_scroller::math_formula() const noexcept {
    return "cell(79, 3y+j) = rom16[c][y] bit (7 - i/4) ? 219 : 32";
}

std::string_view huge_scroller::description() const noexcept {
    return "SCR_HUGE: the 8x16 ROM font blown up to 4x3 full-block cells a pixel, 48 rows tall, "
           "coarse scrolled a cell a retrace in 80x50.";
}

} // namespace

std::unique_ptr <effect_base> make_huge_scroller() {
    return std::make_unique <huge_scroller>();
}

} // namespace demoscene
