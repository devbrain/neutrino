#include "coppers.hh"
#include "../../assets/copper_ramps.hh"
#include "../../runtime/bas_program.hh"
#include "../../text/rom_glyphs.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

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
    static constexpr int dither = 2;

    retrace_task run() override;
    void set_ramp(std::span <const dac_color, 28> ramp, int first);
    void draw_copper_bars(std::span <std::uint8_t> dest);
    void write_text(std::span <std::uint8_t> dest, int x, int y, std::string_view text);

    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::vga_8x16);
};

// setpal: 3·28 - 1 bytes from entry first; the DAC takes an entry at its third byte, so the
// last entry, whose blue is not written, keeps the colour it had.
void dithered_copper::set_ramp(std::span <const dac_color, 28> ramp, int first) {
    screen().set_palette(first, ramp.first(27));
}

void dithered_copper::draw_copper_bars(std::span <std::uint8_t> dest) {
    for (int l = 0; l < 190; ++l) {
        const int shade = growing_band_colour(l);
        for (int x = 0; x < screen_width; ++x) {
            dest[static_cast <std::size_t>(l * screen_width + x)] =
                static_cast <std::uint8_t>(16 + shade + random(dither));
        }
    }
}

void dithered_copper::write_text(std::span <std::uint8_t> dest, int x, int y, std::string_view text) {
    for_each_text_pixel(m_font, text, {x + 8, y}, [&](int px, int py, int j, int k) {
        dest[static_cast <std::size_t>((py + 1) * screen_width + px + 1)] = 0;
        dest[static_cast <std::size_t>(py * screen_width + px)] =
            static_cast <std::uint8_t>(70 - j - k + random(2 * dither));
    });
}

retrace_task dithered_copper::run() {
    set_mode_13h();
    set_ramp(copper_yellow_ramp, 16);
    set_ramp(copper_red_ramp, 50);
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
