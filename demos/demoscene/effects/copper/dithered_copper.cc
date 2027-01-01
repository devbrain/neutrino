#include "coppers.hh"
#include "copper_ramps.hh"
#include "../../runtime/pascal_program.hh"
#include "../../text/rom_glyphs.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Copper bars as a still picture: the growing bars drawn once into mode 13h's pixels,
 *        dithered by a random step, under a title with a drop shadow.
 *
 * Row l of the top 190 rows is colour 16 + g(l) + random(2) of a yellow ramp, g(l) being l less
 * the largest 1 + 2 + ... + n not above it, so the bars are 1, 2, 3, ... rows high, each running
 * the ramp from its first colour, and the random 0 or 1 breaks up the step from one colour to
 * the next. The title's four lines are in the BIOS's 8x16 font: the pixel at row j and column k
 * of a glyph is colour 70 - j - k + random(4) of a red ramp, bright at the glyph's top left and
 * darker to its bottom right, drawn over a black pixel one down and one right, the shadow.
 *
 * Port notes: COPPER4 by Bas van Gaalen ("graphics version of copper-stuff"). Its palette
 * routine writes 83 of a table's 84 bytes, so the DAC never takes the last entry of either ramp,
 * 43 and 77, which keep the BIOS's colours; its random numbers start from Turbo Pascal's seed of
 * 0. It waits for a key; Enter ends it, and it starts again.
 */
class dithered_copper final : public pascal_program {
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
