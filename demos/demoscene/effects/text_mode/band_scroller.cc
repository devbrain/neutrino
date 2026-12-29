#include "text_scrolling.hh"
#include "../../screen/screen_effect.hh"
#include "scrollers.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>
#include <algorithm>

namespace demoscene {

namespace {

/**
 * @brief SMTSCR by Bas van Gaalen and Sven van Heel: the 8x8 ROM font a cell a pixel in a band
 *        of 8 rows at the top of 80x25, scrolled smoothly by pel panning above a line-compare
 *        split that shows the caption still below it.
 *
 * The display starts at row 17, the band, and from scanline 129 shows memory from its start,
 * where the caption is, unpanned. Each retrace the panning steps by 3 round 9; as it comes back
 * to 0 the band's cells move one to the left -- all but each row's first, which stays blank --
 * and the incoming font column is written into the last, a white block on blue or blue. The
 * CRTC shows 79 columns, hiding the one coming in. Writing 1 to end the horizontal sync, the
 * program clears the register's top bit too, the end horizontal blanking's bit 5, which so comes
 * to 2 and blanks columns 0 and 1 -- the cursor, where the caption's line left it at the start of
 * the next row, among them. The program's panning is of 9-pixel characters, 1, 4 and 7 pixels;
 * here it is 0, 3 and 6 of 8. Its font bit starts at 8, nothing, and wraps past 0 to 7 as the
 * next character comes in, so each character after the first shows its last column first. The
 * program ran until a key; R starts it again.
 */
class band_scroller final : public text_screen_effect {
public:
    band_scroller() : text_screen_effect(text_mode::vga_80x25), m_rom(rom_font(text_mode::vga_80x50)) { start(); }

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pel = 3t mod 9 (of 8 here); start address = 17·80; line compare = 128; 79 columns shown; "
               "end horizontal blanking = 2";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SMTSCR: a band of 8 rows scrolled smoothly by pel panning above a split screen that keeps the "
               "caption still.";
    }

private:
    static constexpr int lines = 8;
    static constexpr int first_row = 25 - lines;

    void start();
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    std::size_t m_text = 0;             // the next character of the scroll text
    std::vector <std::uint8_t> m_rom;   // the 8x8 ROM font the text is read from
    int m_char = 0;                     // the character coming in
    int m_bit = 8;                      // the font bit drawn next
    int m_x = 0;                        // the panning
};

constexpr std::string_view band_text = " Bas was here...  ";

void band_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text = 0;
    screen.set_line_compare(lines * screen.glyph_height());
    screen.set_pixel_panning_mode(pixel_panning_mode::above_split);
    screen.set_start_address(first_row * text_mode_canvas::columns);
    screen.set_columns_shown(text_mode_canvas::columns - 1);
    screen.set_end_horizontal_blanking(2);
    screen.write(3, 0, "Hey, a smooth textscroll...", 0x07);
    screen.set_cursor_location(text_mode_canvas::columns);
    m_char = next_char(band_text, m_text);
    m_bit = 8;
    m_x = 0;
}

void band_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void band_scroller::frame() {
    screen().set_pel_panning(m_x);
    m_x = (3 + m_x) % 9;
    if (m_x == 3) {
        for (int y = 0; y < lines; ++y) {
            text_cell* row = &screen().cell(0, first_row + y);
            std::copy(row + 2, row + text_mode_canvas::columns, row + 1);
            const bool lit = (m_rom[static_cast <std::size_t>(m_char * 8 + y)] >> m_bit) & 1;
            screen().cell(text_mode_canvas::columns - 1, first_row + y) =
                lit ? text_cell{0xDB, 0x1F} : text_cell{' ', 0x10};
        }
        // a word: from 0, 65535, whose remainder by 8 is 7
        m_bit = (m_bit + 7) % 8;
        if (m_bit == 0) {
            m_char = next_char(band_text, m_text);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_band_scroller() {
    return std::make_unique <band_scroller>();
}

} // namespace demoscene
