#include "coppers.hh"
#include "../../runtime/bas_program.hh"
#include "../../text/text_mode_canvas.hh"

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
 * @brief COPPER4 by Bas van Gaalen ("graphics version of copper-stuff"): the growing bars drawn
 *        once in mode 13h as a still picture, 190 rows of a yellow ramp dithered at random, and
 *        four lines of a shadowed title in the BIOS's 8x16 font, shaded red across each glyph.
 *
 * Its palette routine writes 83 of a table's 84 bytes, so the DAC never takes the last entry of
 * either ramp, 43 and 77, which keep the BIOS's colours. Its random numbers start from Turbo
 * Pascal's seed of 0. It waits for a key; one that ends starts again.
 */
class dithered_copper final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "row l: 16 + (l - (1 + 2 + ... + n)) + random(2); glyph pixel (j, k): 70 - j - k + random(4)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "COPPER4: the growing copper bars as a still, dithered backdrop under a shadowed title.";
    }

private:
    static constexpr int bar_growth = 1;
    static constexpr int dither = 2;

    retrace_task run() override;
    void set_ramp(std::span <const std::uint8_t> ramp, int first);
    void draw_copper_bars(std::span <std::uint8_t> dest);
    void write_text(std::span <std::uint8_t> dest, int x, int y, std::string_view text);

    std::vector <std::uint8_t> m_font = rom_font(text_mode::vga_80x25);
};

constexpr std::array <std::uint8_t, 3 * 28> bars_ramp{
    4, 4, 2, 8, 8, 4, 12, 12, 6, 16, 16, 8, 20, 20, 10, 24, 24, 12, 28, 28, 14, 32, 32, 16,
    36, 36, 18, 40, 40, 20, 44, 44, 22, 48, 48, 24, 52, 52, 26, 52, 52, 26, 56, 56, 28,
    56, 56, 28, 60, 60, 30, 60, 60, 30, 60, 60, 30, 63, 63, 33, 63, 63, 33, 63, 63, 33,
    63, 63, 33, 63, 63, 33, 60, 60, 30, 56, 56, 28, 52, 52, 26, 48, 48, 24};
constexpr std::array <std::uint8_t, 3 * 28> title_ramp{
    4, 2, 2, 8, 4, 4, 12, 6, 6, 16, 8, 8, 20, 10, 10, 24, 12, 12, 28, 14, 14, 32, 16, 16,
    36, 18, 18, 40, 20, 20, 44, 22, 22, 48, 24, 24, 52, 26, 26, 52, 26, 26, 56, 28, 28,
    56, 28, 28, 60, 30, 30, 60, 30, 30, 60, 30, 30, 63, 33, 33, 63, 33, 33, 63, 33, 33,
    63, 33, 33, 63, 33, 33, 60, 30, 30, 56, 28, 28, 52, 26, 26, 48, 24, 24};

// setpal: 3·28 - 1 bytes from entry first; the DAC takes an entry at its third byte.
void dithered_copper::set_ramp(std::span <const std::uint8_t> ramp, int first) {
    constexpr std::size_t written = 3 * 28 - 1;
    for (std::size_t i = 0; i + 3 <= written; i += 3) {
        screen().set_palette_color(first + static_cast <int>(i / 3), dac_color(ramp[i], ramp[i + 1], ramp[i + 2]));
    }
}

void dithered_copper::draw_copper_bars(std::span <std::uint8_t> dest) {
    int l = 0;
    int height = 1;
    while (l != 190) {
        int rows_left = height;
        height += bar_growth;
        int shade = 0;
        while (rows_left != 0 && l != 190) {
            for (int x = 0; x < 320; ++x) {
                dest[static_cast <std::size_t>(l * screen_width + x)] =
                    static_cast <std::uint8_t>(16 + shade + random(dither));
            }
            ++shade;
            --rows_left;
            ++l;
        }
    }
}

void dithered_copper::write_text(std::span <std::uint8_t> dest, int x, int y, std::string_view text) {
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto glyph = static_cast <std::size_t>(static_cast <unsigned char>(text[i])) * 16;
        for (int j = 0; j < 16; ++j) {
            for (int k = 0; k < 8; ++k) {
                if (((m_font[glyph + static_cast <std::size_t>(j)] << k) & 128) != 0) {
                    const int column = static_cast <int>(i + 1) * 8 + x + k;
                    dest[static_cast <std::size_t>((y + j + 1) * screen_width + column + 1)] = 0;
                    dest[static_cast <std::size_t>((y + j) * screen_width + column)] =
                        static_cast <std::uint8_t>(70 - j - k + random(2 * dither));
                }
            }
        }
    }
}

retrace_task dithered_copper::run() {
    set_mode_13h();
    set_ramp(bars_ramp, 16);
    set_ramp(title_ramp, 50);
    const std::span <std::uint8_t> pixels = screen().pixels();
    draw_copper_bars(pixels);
    write_text(pixels, 10, 100, "Nothing special...");
    write_text(pixels, 10, 116, "Looks very gamish, though. ;-)");
    write_text(pixels, 10, 132, "So-called 'copper'");
    write_text(pixels, 10, 148, "seems to be working alright.");
    while (!key_pressed()) {
        co_await wait_retrace();
    }
}

} // namespace

std::unique_ptr <effect_base> make_dithered_copper() {
    return std::make_unique <dithered_copper>();
}

} // namespace demoscene
