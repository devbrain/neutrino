#include "spirals.hh"
#include "../../geometry/sine_table.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/scroll_text.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A spiral scroller on a moving sine: glyph rows laid flat along a sine that runs the other
 *        way from the text, so the text twists as it scrolls.
 *
 * As in SPIRAL, a table holds one glyph row of the 8x8 ROM font per screen column; each retrace it
 * moves a column left, the next row of the character coming in enters at column 319, and each
 * column is drawn as its 8 bits, 8 pixels from that column on. Column x sits on scanline
 * s[(x + j) mod 255], s a sine of 2 periods over 255 columns and j the phase. Each retrace the
 * pixels the last one drew are cleared, j steps back by one, moving the sine a column right, and
 * columns 0 to 311 are drawn again. Light cyan where the sine's cosine is positive, cyan where it
 * is not.
 *
 * Port notes: SCR_SPRL by Bas van Gaalen (1995), his "spiral scroll - an oldy a-la Amiga". The
 * first character is the text's length byte, 59: Pascal's txt[0].
 */
class amiga_spiral_scroller final : public screen_effect {
public:
    amiga_spiral_scroller();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x + i, s[(x + j) mod 255]) = row[x] bit 7-i ? (cos > 0 ? 11 : 3) : 0; s = 50 + 20·sin(4πn/255), "
               "j -= 1";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SCR_SPRL: the Amiga-style spiral: glyph rows on a sine of 2 periods that moves a step a "
               "retrace, so the text twists as it scrolls.";
    }

private:
    void frame() override;

    static constexpr std::string_view message = " Howdy folks, this is a scroll like in the Amiga days...   ";

    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);
    std::array <std::uint8_t, 256> m_scanlines{};
    std::array <std::uint8_t, 256> m_column_colors{};
    std::array <std::uint8_t, mode_13h.size.width> m_bitmap{};     // a row of the screen
    scroll_text m_text{message};
    std::uint8_t m_phase = 0;
    // The character coming in. Pascal's index 0 is the string's length byte, so that comes in
    // first, once; the text then runs round from its first character.
    unsigned char m_char = static_cast <unsigned char>(message.size());
    glyph_cursor m_row;                     // its glyph row coming in
};

amiga_spiral_scroller::amiga_spiral_scroller()
    : screen_effect(mode_13h, frame_start::keep) {
    fill_sine_table(m_scanlines, {.amplitude = 20, .offset = 50, .turns = 2, .period = 255});
    std::array <double, 256> cosine{};
    fill_sine_table(cosine, {.turns = 2, .period = 255, .shape = wave::cosine});
    for (std::size_t i = 0; i < m_column_colors.size(); ++i) {
        m_column_colors[i] = cosine[i] > 0.0 ? 11 : 3;               // light cyan, cyan
    }
}

void amiga_spiral_scroller::frame() {
    scroll_left(m_bitmap, 1);
    m_bitmap.back() = m_font.row(m_char, m_row.column());
    const auto at = [this](std::size_t x) { return (x + m_phase) % 255; };
    for (std::size_t x = 0; x + 8 < m_bitmap.size(); ++x) {
        const auto row = screen().row(m_scanlines[at(x)]);
        for (std::size_t i = 0; i <= 7; ++i) {
            row[x + i] = 0;
        }
    }
    --m_phase;
    for (std::size_t x = 0; x + 8 < m_bitmap.size(); ++x) {
        const auto row = screen().row(m_scanlines[at(x)]);
        for (std::size_t i = 0; i <= 7; ++i) {
            row[x + i] = glyph_bit(m_bitmap[x], static_cast <int>(i)) ? m_column_colors[at(x)] : std::uint8_t{0};
        }
    }
    if (m_row.advance()) {
        m_char = m_text.next();
    }
}

} // namespace

std::unique_ptr <effect_base> make_amiga_spiral_scroller() {
    return std::make_unique <amiga_spiral_scroller>();
}

} // namespace demoscene
