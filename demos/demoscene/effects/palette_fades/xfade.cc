#include "palette_fades.hh"
#include "../../runtime/bas_program.hh"
#include "../../text/text_mode_canvas.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief XFADE by Bas van Gaalen: credits cross-faded, a line at a time, in three DAC entries.
 *
 * A line of text is drawn at the middle of the screen in the 8x8 ROM font, a pixel already lit
 * by the line before taking the sum of the two colours, 3. Over 64 retraces the new line's entry
 * rises to green and the old one's falls to black, so the shared pixels -- entry 3 -- stay
 * green; after a second or two the next line is drawn in the other entry, the old one's pixels
 * cleared. The program ran until Esc; here it runs until the card is left.
 */
class xfade final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "new: (i/2, i, i/2), old: ((63 - i)/2, 63 - i, (63 - i)/2), i = 0..63; both lit: 3";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "XFADE: Bas's credits, each line cross-faded into the next through three DAC entries.";
    }

private:
    retrace_task run() override;
    void clear_text(std::uint8_t color, std::uint8_t new_color);
    void write_text(std::uint8_t color, std::uint8_t current, std::string_view text);

    static constexpr std::array <std::string_view, 13> credits{
        "This cross-fade", "routine was made by", "Bas van Gaalen", "Code and idea", "inspired by",
        "David Proper", "This routine was", "enhanced a bit", "in comparison with", "David's one...",
        "cu later", "alligator!", ""};

    std::vector <std::uint8_t> m_font = rom_font(text_mode::vga_80x50);  // getfont(font8x8)
};

void xfade::clear_text(std::uint8_t color, std::uint8_t new_color) {
    const auto pixels = screen().pixels();
    for (int x = 0; x < 320; ++x) {
        for (int y = 100; y <= 107; ++y) {
            std::uint8_t& pixel = pixels[static_cast <std::size_t>(y * 320 + x)];
            if (pixel == color) {
                pixel = 0;
            } else if (pixel != 0) {
                pixel = new_color;
            }
        }
    }
}

void xfade::write_text(std::uint8_t color, std::uint8_t current, std::string_view text) {
    const auto pixels = screen().pixels();
    const int x = (320 - 8 * static_cast <int>(text.size())) / 2;
    const int y = 100;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto glyph = static_cast <std::size_t>(static_cast <unsigned char>(text[i])) * 8;
        const int left = x + static_cast <int>(i + 1) * 8;
        for (int j = 0; j < 8; ++j) {
            for (int k = 0; k < 8; ++k) {
                if (((m_font[glyph + static_cast <std::size_t>(j)] << k) & 128) != 0) {
                    std::uint8_t& pixel = pixels[static_cast <std::size_t>((y + j) * 320 + left + k)];
                    pixel = pixel == current ? static_cast <std::uint8_t>(color + current) : color;
                }
            }
        }
    }
}

retrace_task xfade::run() {
    set_mode_13h();
    screen().set_palette_color(1, dac_color(0, 0, 0));
    screen().set_palette_color(2, dac_color(0, 0, 0));
    screen().set_palette_color(3, dac_color(63 / 2, 63, 63 / 2));
    std::uint8_t color = 1;
    std::size_t line = 0;
    for (;;) {
        const auto other = static_cast <std::uint8_t>(3 - color);
        clear_text(color, other);
        write_text(color, other, credits[line]);
        for (int i = 0; i < 64; ++i) {
            co_await wait_retrace();
            screen().set_palette_color(color, dac_color(i / 2, i, i / 2));
            screen().set_palette_color(other, dac_color((63 - i) / 2, 63 - i, (63 - i) / 2));
        }
        co_await wait_key(1);
        color = static_cast <std::uint8_t>(color % 2 + 1);
        line = (line + 1) % credits.size();
    }
}

} // namespace

std::unique_ptr <effect_base> make_xfade() {
    return std::make_unique <xfade>();
}

} // namespace demoscene
