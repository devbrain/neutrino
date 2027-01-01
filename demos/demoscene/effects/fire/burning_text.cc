#include "fires.hh"
#include "../../raster/fire_blur.hh"
#include "../../raster/pixel_passes.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/rom_glyphs.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A burning word: the letters seed a fire with random heat each frame, and a blur carries
 *        the heat up off them as flames.
 *
 * The fire is a screen of heat of its own. Each frame, where a letter's pixel, 231, is brighter
 * than what the screen shows there, the fire's pixel gets a random heat from 0 to 231; the bottom
 * six rows are set to 255 at one column in six, chosen at random; then each pixel becomes the mean
 * of eight around it, the two beside it and the three under it on each of the next two rows, less
 * 3, the taps wrapping round the edges. The fire is shown six rows down, so its flaring rows fall
 * off the bottom of the screen. The colours run from black through blue and red to yellow and
 * white.
 *
 * Port notes: firelogo.cpp by Johan Gardhage (retro-demoeffects). The program burns a picture of
 * unknown origin; here the word is NEUTRINO in the VGA's 8x8 font, each dot 3x3 pixels, in the
 * colour the picture's letters had, 231.
 */
class burning_text final : public screen_effect {
    static constexpr int width = window_320x240.size.width;
    static constexpr int height = window_320x240.size.height;

public:
    burning_text();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) ← (Σ c of 8 below and beside) / 8 - 3, logo pixels ← RANDOM(logo)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "firelogo.cpp: a word set on fire, its letters seeding the flames that rise off them.";
    }

private:
    static constexpr int fire_height = 6;
    static constexpr int flare_one_in = 6;
    static constexpr std::string_view word = "NEUTRINO";
    static constexpr int dot = 3;
    static constexpr std::uint8_t lit = 231;

    void frame() override;

    glibc_random m_random;
    std::vector <std::uint8_t> m_logo = std::vector <std::uint8_t>(width * height);
    std::vector <std::uint8_t> m_fire = std::vector <std::uint8_t>(width * height);
};

burning_text::burning_text()
    : screen_effect(window_320x240, frame_start::clear) {
    const int left = centred(width, static_cast <int>(word.size()) * 8 * dot);
    const int top = 100 + centred(30, 8 * dot);
    // the 8x8 font, each pixel a dot of dot x dot
    for_each_text_pixel(rom_glyphs::of(neutrino::bios_font::cga_8x8), word, {0, 0}, [&](int x, int y) {
        for (int row = 0; row < dot; ++row) {
            for (int column = 0; column < dot; ++column) {
                const int at = (top + y * dot + row) * width + left + x * dot + column;
                m_logo[static_cast <std::size_t>(at)] = lit;
            }
        }
    });
    screen().set_palette(0, truncated_gradient(24, dac_color(0, 0, 0), dac_color(0, 0, 31)));
    screen().set_palette(24, truncated_gradient(24, dac_color(0, 0, 31), dac_color(63, 0, 0)));
    screen().set_palette(48, truncated_gradient(16, dac_color(63, 0, 0), dac_color(63, 63, 0)));
    screen().set_palette(64, truncated_gradient(64, dac_color(63, 63, 0), dac_color(63, 63, 63)));
    screen().set_palette(128, truncated_gradient(128, dac_color(63, 63, 63), dac_color(63, 63, 63)));
}

void burning_text::frame() {
    const auto pixels = screen().pixels();
    for (int y = 100; y < 130; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto offset = static_cast <std::size_t>(y * width + x);
            if (m_logo[offset] > pixels[offset]) {
                m_fire[offset] = static_cast <std::uint8_t>(random_scaled(m_random, m_logo[offset]));
            }
        }
    }
    flare_bottom(m_fire, fire_height, flare_one_in, m_random);
    mean_blur(m_fire, blur_8_taps, 3, blur_edges::wrap);
    // only the top of the flames shows: the fire's rows from the first, moved down by six
    copy_rows(pixels, m_fire, width, fire_height);
}

} // namespace

std::unique_ptr <effect_base> make_burning_text() {
    return std::make_unique <burning_text>();
}

} // namespace demoscene
