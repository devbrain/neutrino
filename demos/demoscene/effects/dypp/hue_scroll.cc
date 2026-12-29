#include "dypps.hh"
#include "../../runtime/bas_program.hh"
#include "../../text/text_mode_canvas.hh"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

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

    std::vector <std::uint8_t> m_font = rom_font(text_mode::vga_80x25);
};

retrace_task hue_scroll::run() {
    set_mode_13h();
    const std::span <std::uint8_t> pixels = screen().pixels();
    std::size_t index = 1;
    do {
        const auto glyph = static_cast <std::size_t>(static_cast <unsigned char>(text[index - 1])) * 16;
        index = 1 + index % text.size();
        for (int bit = 7; bit >= 0; --bit) {
            co_await wait_retrace();
            for (int line = 0; line < 16; ++line) {
                const auto row = pixels.begin() + (top + line) * screen_width;
                std::copy(row + 1, row + screen_width, row);
                const int on = (m_font[glyph + static_cast <std::size_t>(line)] >> bit) & 1;
                const int hue = 32 + (static_cast <int>(index) & 0x1f) + line + bit;
                row[screen_width - 1] = static_cast <std::uint8_t>(on * hue);
            }
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_hue_scroll() {
    return std::make_unique <hue_scroll>();
}

} // namespace demoscene
