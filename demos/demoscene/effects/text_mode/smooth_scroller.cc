#include "scrollers.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/scroll_text.hh"

#include <cstdint>
#include <string_view>
#include <memory>

namespace demoscene {

namespace {

constexpr std::string_view smooth_text =
    " Hardware-Smooth-Text-Scroll. Made by Bas van Gaalen and Sven van Heel...    ";
constexpr int smooth_band_rows = 16;     // the rows of the scrolling band

/**
 * @brief SCR_SMTH by Bas van Gaalen and Sven van Heel (1994): the 8x16 ROM font blown up to a
 *        cell a pixel in 80x25, scrolled pixel by pixel with pel panning under a line-compare
 *        split that keeps the caption still.
 */
class smooth_scroller final : public text_screen_effect {
public:
    smooth_scroller() : text_screen_effect(text_mode::vga_80x25) { start(); }

    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    void start();
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    scroll_text m_text{smooth_text};
    rom_glyphs m_rom = rom_glyphs::of(neutrino::bios_font::vga_8x16);
    unsigned char m_char = 0;           // the character coming in
    glyph_cursor m_column;              // its column coming in
    int m_pixel = 0;                    // the pixels of the incoming column shown
};

void smooth_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text.restart();
    m_char = m_text.next();
    m_column.restart();
    m_pixel = 0;
    // The band of rows 9-24 shows at the top; after scanline 256 the split shows memory from
    // address 0, where the caption is, unpanned. The CRTC shows 79 columns, hiding the one coming
    // in, and its end horizontal blanking of 2 blanks columns 0 and 1 -- the cursor, left at
    // address 0, among them.
    set_split_band(screen, smooth_band_rows);
    screen.set_columns_shown(text_mode_canvas::columns - 1);
    screen.set_end_horizontal_blanking(2);
    screen.write(3, 0, "Hey, a REAL smooth textscroll!", 0x07);
}

void smooth_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void smooth_scroller::frame() {
    // Three pixels a retrace; past a cell, memory moves a cell and the panning starts over.
    m_pixel += 3;
    if (m_pixel >= 8) {
        m_pixel -= 8;
        const int first_row = screen().rows() - smooth_band_rows;
        for (int y = 0; y < smooth_band_rows; ++y) {
            scroll_left(screen().row(first_row + y), 1);
        }
        feed_cells(screen(), first_row, 1, m_rom, m_char, m_column.column(), text_cell{0xDB, 0x1F},
                   text_cell{' ', 0x10});
        if (m_column.advance()) {
            m_char = m_text.next();
        }
    }
    screen().set_pel_panning(m_pixel);
}

std::string_view smooth_scroller::math_formula() const noexcept {
    return "pel = 3t mod 8; start address = 9·80; line compare = 256; 79 columns shown; "
           "end horizontal blanking = 2";
}

std::string_view smooth_scroller::description() const noexcept {
    return "SCR_SMTH: pel panning moves the band pixel by pixel, a line-compare split keeps the "
           "caption still, and the CRTC shows 79 columns to hide the one coming in and blanks "
           "the first two.";
}

} // namespace

std::unique_ptr <effect_base> make_smooth_scroller() {
    return std::make_unique <smooth_scroller>();
}

} // namespace demoscene
