#include "dypps.hh"
#include "../../runtime/bas_program.hh"
#include "../../text/scroll_text.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief SCR_VGA by Bas van Gaalen, his "basic VGA scroll": the BIOS's 8x16 font scrolled a pixel
 *        a retrace along the screen's foot, in colours of the BIOS palette's hues that shift with
 *        the line, the column and the character.
 *
 * Each retrace it moves each of the text's sixteen lines a pixel to the left and draws the next
 * column of the character at its end. A line's move reads a pixel past its end, the next line's
 * first, which the new column then covers.
 */
class hue_scroll final : public bas_program {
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
    const std::span <std::uint8_t> pixels = screen().pixels();
    scroll_text scroll(text);
    do {
        const unsigned char c = scroll.next();
        // Bas's index into the text, counted from 1, has moved on to the next character
        const int index = static_cast <int>(scroll.position()) + 1;
        for (int bit = 7; bit >= 0; --bit) {
            co_await wait_retrace();
            std::array <std::uint8_t, 16> hues{};
            for (int line = 0; line < 16; ++line) {
                const auto row = pixels.begin() + (top + line) * screen_width;
                std::copy(row + 1, row + screen_width, row);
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
