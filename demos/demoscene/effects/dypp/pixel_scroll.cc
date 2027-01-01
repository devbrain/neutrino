#include "dypps.hh"
#include "../../raster/scroll.hh"
#include "../../runtime/pascal_program.hh"
#include "../../text/scroll_text.hh"

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A pixel scroller: each retrace the next column of the character is drawn at the right
 *        edge, and the text's eight lines move a pixel left.
 *
 * The 8x8 font's rows are on lines 192 to 199, each line a colour of its own, blue through light
 * cyan and back, so the letters pass through fixed stripes. After a character's 8 columns the
 * text's next character comes in.
 *
 * Port notes: VGASCROL.PAS by Bas van Gaalen, "neat and simple, one of the first!". It asks the
 * BIOS for the font of INT 43h, which a VGA keeps pointing at its 8x8 font. It starts its text
 * again one short of the end, so the last character, a space, never shows.
 */
class pixel_scroll final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel (319, 192 + i) = ColTab[i] where bit c of font[ch][i], then x ← x - 1";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "VGASCROL: the 8x8 font scrolled a pixel a retrace in rows from blue to light cyan.";
    }

private:
    static constexpr std::string_view text = "Hai, this is a scroller...      ";
    static constexpr int top = 24 * 8;

    retrace_task run() override;

    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);
};

// The text-mode colours blue, light blue, cyan and light cyan, as palette indices
constexpr std::array <std::uint8_t, 8> colors{1, 9, 3, 11, 11, 3, 9, 1};

retrace_task pixel_scroll::run() {
    set_mode_13h();
    scroll_text scroll(text, last_character::hidden);
    do {
        const unsigned char c = scroll.next();
        for (int column = 0; column < 8; ++column) {
            feed_column(screen(), screen_width - 1, top, m_font, c, column, colors);
            co_await wait_retrace();
            for (int j = 0; j < 8; ++j) {
                scroll_left(screen().row(top + j), 1);
            }
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_pixel_scroll() {
    return std::make_unique <pixel_scroll>();
}

} // namespace demoscene
