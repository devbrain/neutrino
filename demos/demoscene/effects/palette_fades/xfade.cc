#include "palette_fades.hh"
#include "../../bas_program.hh"
#include "../../text_mode_canvas.hh"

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
    void cleartxt(std::uint8_t col, std::uint8_t new_col);
    void writetxt(std::uint8_t col, std::uint8_t cur, std::string_view txt);

    static constexpr std::array <std::string_view, 13> creds{
        "This cross-fade", "routine was made by", "Bas van Gaalen", "Code and idea", "inspired by",
        "David Proper", "This routine was", "enhanced a bit", "in comparison with", "David's one...",
        "cu later", "alligator!", ""};

    std::vector <std::uint8_t> m_font = rom_font(text_mode::vga_80x50);  // getfont(font8x8)
};

void xfade::cleartxt(std::uint8_t col, std::uint8_t new_col) {
    const auto pixels = screen().pixels();
    for (int x = 0; x <= 319; ++x) {
        for (int y = 100; y <= 107; ++y) {
            std::uint8_t& pixel = pixels[static_cast <std::size_t>(y * 320 + x)];
            if (pixel == col) {
                pixel = 0;
            } else if (pixel != 0) {
                pixel = new_col;
            }
        }
    }
}

void xfade::writetxt(std::uint8_t col, std::uint8_t cur, std::string_view txt) {
    const auto pixels = screen().pixels();
    const int x = (320 - 8 * static_cast <int>(txt.size())) / 2;
    const int y = 100;
    for (int i = 1; i <= static_cast <int>(txt.size()); ++i) {
        const auto ch = static_cast <std::size_t>(static_cast <unsigned char>(txt[static_cast <std::size_t>(i - 1)]));
        for (int j = 0; j <= 7; ++j) {
            for (int k = 0; k <= 7; ++k) {
                if (((m_font[ch * 8 + static_cast <std::size_t>(j)] << k) & 128) != 0) {
                    std::uint8_t& pixel = pixels[static_cast <std::size_t>((y + j) * 320 + i * 8 + x + k)];
                    pixel = pixel == cur ? static_cast <std::uint8_t>(col + cur) : col;
                }
            }
        }
    }
}

retrace_task xfade::run() {
    setvideo();
    setrgb(1, 0, 0, 0);
    setrgb(2, 0, 0, 0);
    setrgb(3, 63 / 2, 63, 63 / 2);
    std::uint8_t curcol = 1;
    std::size_t txtidx = 0;
    for (;;) {
        const auto other = static_cast <std::uint8_t>(3 - curcol);
        cleartxt(curcol, other);
        writetxt(curcol, other, creds[txtidx]);
        for (int i = 0; i <= 63; ++i) {
            co_await vretrace();
            setrgb(curcol, i / 2, i, i / 2);
            setrgb(other, (63 - i) / 2, 63 - i, (63 - i) / 2);
        }
        co_await waitkey(1);
        curcol = static_cast <std::uint8_t>(curcol % 2 + 1);
        txtidx = (txtidx + 1) % creds.size();
    }
}

} // namespace

std::unique_ptr <effect_base> make_xfade() {
    return std::make_unique <xfade>();
}

} // namespace demoscene
