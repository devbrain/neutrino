#include "dypps.hh"
#include "../../runtime/bas_program.hh"
#include "../../text/text_mode_canvas.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief VGASCROL by Bas van Gaalen, "neat and simple, one of the first!": the BIOS's 8x8 font
 *        scrolled along the screen's foot a pixel a retrace, in rows from blue through light cyan
 *        and back.
 *
 * Each retrace it draws the next column of the character at the right edge, then moves the
 * text's eight lines a pixel to the left. It asks the BIOS for the font of INT 43h, which a VGA
 * keeps pointing at its 8x8 font. Its text's last character, a space, is never shown: it starts
 * again one short of the end.
 */
class pixel_scroll final : public bas_program {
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

    std::vector <std::uint8_t> m_font = rom_font(text_mode::vga_80x50);
};

// The text-mode colours blue, light blue, cyan and light cyan, as palette indices
constexpr std::array <std::uint8_t, 8> colors{1, 9, 3, 11, 11, 3, 9, 1};

retrace_task pixel_scroll::run() {
    set_mode_13h();
    const std::span <std::uint8_t> pixels = screen().pixels();
    std::size_t pos = 0;
    do {
        const auto glyph = static_cast <std::size_t>(static_cast <unsigned char>(text[pos])) * 8;
        for (int column = 0; column < 8; ++column) {
            for (int i = 0; i < 8; ++i) {
                const bool on = (m_font[glyph + static_cast <std::size_t>(i)] & (128 >> column)) != 0;
                pixels[static_cast <std::size_t>((top + i) * screen_width + 319)] =
                    on ? colors[static_cast <std::size_t>(i)] : std::uint8_t{0};
            }
            co_await wait_retrace();
            for (int j = 0; j < 8; ++j) {
                const auto row = pixels.begin() + (top + j) * screen_width;
                std::copy(row + 1, row + screen_width, row);
            }
        }
        if (++pos == text.size() - 1) {     // the text's last character never shows
            pos = 0;
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_pixel_scroll() {
    return std::make_unique <pixel_scroll>();
}

} // namespace demoscene
