#include "spirals.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/scroll_text.hh"

#include <euler/core/types.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A spiral scroller: each glyph row of a scroll text laid flat at its own column of a sine,
 *        so the text stands up where the sine is steep and folds flat where it turns.
 *
 * A table holds one glyph row, 8 bits of the 8x8 ROM font, per screen column. Each retrace it
 * moves a column left and the next row of the character coming in enters at column 320. Columns
 * 1 to 312 are then drawn in order, each its 8 bits as 8 pixels from that column on, on scanline
 * 146 + s[x], s a still sine of 2.5 periods. Where the sine climbs about a pixel a column, the
 * rows stack into a slanted glyph; where it is flat, the next columns' pixels cover them, so the
 * text seems wound round a cylinder. Light cyan where the sine's cosine is positive, cyan where it
 * is not.
 *
 * Port notes: SPIRAL by Bas van Gaalen (1994). The text's last character is never shown: the
 * program starts over one before it.
 */
class spiral_scroller final : public screen_effect {
public:
    spiral_scroller();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x + k, 146 + s[x]) = row[x] bit 7-k ? (cos ≤ 0 ? 3 : 11) : 0; s[x] = 22 + 22·sin(5πx/320)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SPIRAL: a scroll text's glyph rows side by side on a still sine of 2.5 periods, each 8 pixels "
               "wide, cyan or light cyan by the cosine's sign.";
    }

private:
    void frame() override;

    static constexpr int amplitude = 22;
    static constexpr std::string_view message = "HOWDY FOLKS, THIS SEEMS TO WORK...         ";

    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);
    std::array <int, 321> m_column_heights{};
    std::array <std::uint8_t, 321> m_glyph_rows{};
    std::array <std::uint8_t, 321> m_column_colors{};
    scroll_text m_text{message, last_character::hidden};
    unsigned char m_char = 0;               // the character coming in
    glyph_cursor m_row;                     // its glyph row coming in
};

spiral_scroller::spiral_scroller()
    : screen_effect(mode_13h, frame_start::keep) {
    constexpr double step = 5.0 * euler::constants <double>::pi / 320.0;
    for (std::size_t i = 0; i <= 320; ++i) {
        const double angle = static_cast <double>(i) * step;
        m_column_heights[i] = static_cast <int>(std::lround(std::sin(angle) * amplitude)) + amplitude;
        // cos <= 0 from a quarter period to three quarters, ends included: exactly, as the
        // formula has it, where a double would leave the cosine a hair above 0
        const int phase = static_cast <int>(i) * 5 % 640;
        m_column_colors[i] = phase >= 160 && phase <= 480 ? 3 : 11;  // cyan, light cyan
    }
    m_char = m_text.next();
}

void spiral_scroller::frame() {
    scroll_left(m_glyph_rows, 1);
    m_glyph_rows[320] = m_font.row(m_char, m_row.column());
    for (std::size_t j = 1; j <= 312; ++j) {
        const auto row = screen().row(190 - 2 * amplitude + m_column_heights[j]);
        for (std::size_t k = 0; k <= 7; ++k) {
            row[j + k] = glyph_bit(m_glyph_rows[j], static_cast <int>(k)) ? m_column_colors[j] : std::uint8_t{0};
        }
    }
    if (m_row.advance()) {
        m_char = m_text.next();
    }
}

} // namespace

std::unique_ptr <effect_base> make_spiral_scroller() {
    return std::make_unique <spiral_scroller>();
}

} // namespace demoscene
