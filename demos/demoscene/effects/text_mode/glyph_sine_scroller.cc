#include "scrollers.hh"
#include "../../geometry/sine_table.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/scroll_text.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

constexpr std::string_view glyph_sine_text = "Another way to scroll... :-)     ";

/**
 * @brief A pixel-smooth sine scroller in text mode: eight characters redefined as a dash on each
 *        of their eight glyph rows, so a font pixel can sit on any scanline.
 *
 * Characters 128 to 135 are redefined, 128 + i a three-pixel dash on glyph row i, and the 80x50
 * screen's cells are 8 scanlines tall. The text's 8x8 ROM glyphs move a column a retrace through a
 * bitmap of 80 columns of 8 pixels. Each column x has a scanline s = sine[(phase + x) mod 255],
 * 250 + 75·sin over two turns of the table, and a lit pixel (x, y) lands on scanline s + 8y: in
 * the cell at row s/8 + y, as character 128 + s mod 8. Each retrace the dashes drawn the retrace
 * before are cleared to spaces first, and the phase goes back by one, so the wave moves along the
 * text.
 *
 * Port notes: SCR_TXT1 by Bas van Gaalen (1994); the cursor blinks after its caption. R starts it
 * again.
 */
class glyph_sine_scroller final : public text_screen_effect {
public:
    glyph_sine_scroller();

    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    void start();
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    scroll_text m_text{glyph_sine_text};
    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);
    std::array <int, 255> m_sine{};             // the scanline of each phase
    unsigned char m_char = 0;                   // the character coming in
    glyph_cursor m_column;                      // its column coming in
    int m_phase = 0;                            // the sine's phase
    std::array <std::array <bool, 8>, text_mode_canvas::columns> m_bitmap{};   // the font pixels on screen
    std::vector <int> m_dashes;                 // the cells holding a dash
};

glyph_sine_scroller::glyph_sine_scroller()
    : text_screen_effect(text_mode::vga_80x50) {
    fill_sine_table(m_sine, {.amplitude = 75, .offset = 250, .turns = 2});
    start();
}

void glyph_sine_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text.restart();
    m_char = m_text.next();
    m_column.restart();
    m_phase = 0;
    m_bitmap = {};
    m_dashes.clear();
    screen.write(1, 0, "In case you don't believe it: this is textmode...", 0x0F);
    screen.set_cursor_location(50);    // right after the caption, blinking
    // Character 128 + i: a three-pixel dash on glyph row i.
    define_row_glyphs(screen, 128, 0x07);
}

void glyph_sine_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
}

void glyph_sine_scroller::frame() {
    // The font pixels move a column left; the character's next column comes in.
    scroll_left(m_bitmap, 1);
    for (int font_row = 0; font_row < 8; ++font_row) {
        m_bitmap.back()[static_cast <std::size_t>(font_row)] = m_font.lit(m_char, font_row, m_column.column());
    }
    text_mode_canvas& s = screen();
    for (const int address : m_dashes) {
        s.memory()[static_cast <std::size_t>(address)].character = ' ';
    }
    m_dashes.clear();
    // A font pixel at column x, row y lands on scanline sine + 8y: cell row (sine / 8 + y), the
    // dash on glyph row sine mod 8.
    for (int x = 0; x < text_mode_canvas::columns; ++x) {
        const int scanline = m_sine[static_cast <std::size_t>((m_phase + x) % 255)];
        for (int y = 0; y < 8; ++y) {
            if (m_bitmap[static_cast <std::size_t>(x)][static_cast <std::size_t>(y)]) {
                const int row = y + scanline / 8;
                s.cell(x, row).character = static_cast <std::uint8_t>(128 + scanline % 8);
                m_dashes.push_back(row * text_mode_canvas::columns + x);
            }
        }
    }
    m_phase = (m_phase + 254) % 255;
    if (m_column.advance()) {
        m_char = m_text.next();
    }
}

std::string_view glyph_sine_scroller::math_formula() const noexcept {
    return "s(x) = 250 + 75·sin(4π(x - t)/255); cell(x, y + s/8) = 128 + s mod 8";
}

std::string_view glyph_sine_scroller::description() const noexcept {
    return "SCR_TXT1: characters 128-135 redefined as dashes on glyph rows 0-7 put each font pixel on its "
           "exact scanline: a pixel-smooth sine scroll in text mode.";
}

} // namespace

std::unique_ptr <effect_base> make_glyph_sine_scroller() {
    return std::make_unique <glyph_sine_scroller>();
}

} // namespace demoscene
