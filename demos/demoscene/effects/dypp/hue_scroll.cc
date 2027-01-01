#include "dypps.hh"
#include "../../raster/scroll.hh"
#include "../../runtime/pascal_program.hh"
#include "../../text/scroll_text.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A pixel scroller in the 8x16 font whose colours change across the letters: each retrace
 *        the text's 16 lines move a pixel left and the next column of the character comes in
 *        at the right edge.
 *
 * A new pixel's colour is 32 + (the character's index mod 32) + its line + the column's bit, 7
 * at the glyph's left to 0 at its right: entries of the BIOS palette's hue wheels, so each
 * character is a slanting run of hues, and the next starts a hue further on.
 *
 * Port notes: SCR_VGA.PAS by Bas van Gaalen, his "basic VGA scroll". A line's move reads a pixel
 * past its end, the next line's first, which the new column then covers.
 */
class hue_scroll final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel (319, 184 + l) = bit b of font[ch][l] · (32 + (i and 31) + l + b), then x ← x - 1";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SCR_VGA: the 8x16 font scrolled a pixel a retrace in the BIOS palette's shifting hues.";
    }

private:
    static constexpr std::string_view text = "This is just an example of a very basic graphics scroll...   ";
    static constexpr int top = 23 * 8;

    retrace_task run() override;

    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::vga_8x16);
};

retrace_task hue_scroll::run() {
    set_mode_13h();
    scroll_text scroll(text);
    do {
        const unsigned char c = scroll.next();
        // Bas's index into the text, counted from 1, has moved on to the next character
        const int index = static_cast <int>(scroll.position()) + 1;
        for (int bit = 7; bit >= 0; --bit) {
            co_await wait_retrace();
            std::array <std::uint8_t, 16> hues{};
            for (int line = 0; line < 16; ++line) {
                scroll_left(screen().row(top + line), 1);
                hues[static_cast <std::size_t>(line)] = static_cast <std::uint8_t>(32 + (index & 0x1f) + line + bit);
            }
            feed_column(screen(), screen_width - 1, top, m_font, c, 7 - bit, hues);
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_hue_scroll() {
    return std::make_unique <hue_scroll>();
}

} // namespace demoscene
