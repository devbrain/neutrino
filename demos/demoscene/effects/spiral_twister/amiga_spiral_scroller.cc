#include "spirals.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/scroll_text.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief SCR_SPRL by Bas van Gaalen (1995), his "spiral scroll - an oldy a-la Amiga": SPIRAL's
 *        glyph rows on a sine of 2 periods that moves a step a retrace, in mode 13h.
 *
 * Each retrace the rows move a column left and the next row of the 8x8 ROM font comes in at
 * column 319; the pixels the last retrace drew are cleared, the sine moves, and columns 0 to 311
 * are drawn, each its glyph row's 8 bits as 8 pixels from it on. Light cyan where the sine's
 * cosine is positive, cyan elsewhere. The first character is the text's length byte, 59: Pascal's
 * txt[0].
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

    static constexpr std::string_view txt = " Howdy folks, this is a scroll like in the Amiga days...   ";

    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);
    std::array <std::uint8_t, 256> m_stab{};
    std::array <std::uint8_t, 256> m_ctab{};
    std::array <std::uint8_t, 320> m_bitmap{};
    scroll_text m_text{txt};
    std::uint8_t m_j = 0;
    // The character coming in. Pascal's index 0 is the string's length byte, so that comes in
    // first, once; the text then runs round from its first character.
    unsigned char m_ch = static_cast <unsigned char>(txt.size());
    glyph_cursor m_row;                     // its glyph row coming in
};

amiga_spiral_scroller::amiga_spiral_scroller()
    : screen_effect(mode_13h, frame_start::keep) {
    for (std::size_t i = 0; i < 256; ++i) {
        const double angle = static_cast <double>(i) * 4.0 * std::numbers::pi / 255.0;
        m_stab[i] = static_cast <std::uint8_t>(std::lround(std::sin(angle) * 20.0) + 50);
        m_ctab[i] = std::cos(angle) > 0.0 ? 11 : 3;         // light cyan, cyan
    }
}

void amiga_spiral_scroller::frame() {
    std::copy(m_bitmap.begin() + 1, m_bitmap.end(), m_bitmap.begin());
    m_bitmap[319] = m_font.row(m_ch, m_row.column());
    const auto at = [this](std::size_t x) { return (x + m_j) % 255; };
    for (std::size_t x = 0; x <= 319 - 8; ++x) {
        const auto row = screen().row(m_stab[at(x)]);
        for (std::size_t i = 0; i <= 7; ++i) {
            row[x + i] = 0;
        }
    }
    --m_j;
    for (std::size_t x = 0; x <= 319 - 8; ++x) {
        const auto row = screen().row(m_stab[at(x)]);
        for (std::size_t i = 0; i <= 7; ++i) {
            row[x + i] = ((m_bitmap[x] << i) & 128) == 128 ? m_ctab[at(x)] : std::uint8_t{0};
        }
    }
    if (m_row.advance()) {
        m_ch = m_text.next();
    }
}

} // namespace

std::unique_ptr <effect_base> make_amiga_spiral_scroller() {
    return std::make_unique <amiga_spiral_scroller>();
}

} // namespace demoscene
