#include "fires.hh"
#include "../../raster/retro_gfx.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"
#include "../../runtime/glibc_random.hh"
#include "../../text/text_mode_canvas.hh"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief firelogo by Johan Gardhage (retro-demoeffects): a logo set on fire. Each frame its
 *        pixels seed the flames with random heat below their own colour, the bottom rows flare
 *        at random columns, and an 8-pixel blur that wraps round the edges carries the heat up.
 *
 * The program burns a picture of unknown origin. Here the logo is the word NEUTRINO in the
 * VGA's 8x8 font, each dot 3x3 pixels, in its brightest colour, 231, where the picture's
 * letters had it.
 */
class firelogo final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

public:
    firelogo();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) ← (Σ c of 8 below and beside) / 8 - 3, logo pixels ← RANDOM(logo)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "firelogo.cpp: a word set on fire, its letters seeding the flames that rise off them.";
    }

private:
    static constexpr int fire_height = 6;
    static constexpr int fire_chaos = 6;
    static constexpr std::string_view word = "NEUTRINO";
    static constexpr int dot = 3;
    static constexpr std::uint8_t lit = 231;

    void frame() override;

    glibc_random m_random;
    std::vector <std::uint8_t> m_logo = std::vector <std::uint8_t>(width * height);
    std::vector <std::uint8_t> m_fire = std::vector <std::uint8_t>(width * height);
};

firelogo::firelogo()
    : screen_effect(retro_320x240, frame_start::clear) {
    const std::vector <std::uint8_t> font = rom_font(text_mode::vga_80x50);
    const int left = (width - static_cast <int>(word.size()) * 8 * dot) / 2;
    const int top = 100 + (30 - 8 * dot) / 2;
    for (std::size_t i = 0; i < word.size(); ++i) {
        const auto glyph = static_cast <std::size_t>(static_cast <unsigned char>(word[i])) * 8;
        for (int row = 0; row < 8 * dot; ++row) {
            for (int column = 0; column < 8 * dot; ++column) {
                if (((font[glyph + static_cast <std::size_t>(row / dot)] << (column / dot)) & 0x80) != 0) {
                    const int x = left + static_cast <int>(i) * 8 * dot + column;
                    m_logo[static_cast <std::size_t>((top + row) * width + x)] = lit;
                }
            }
        }
    }
    screen().set_palette(0, retro_gradient(24, dac_color(0, 0, 0), dac_color(0, 0, 31)));
    screen().set_palette(24, retro_gradient(24, dac_color(0, 0, 31), dac_color(63, 0, 0)));
    screen().set_palette(48, retro_gradient(16, dac_color(63, 0, 0), dac_color(63, 63, 0)));
    screen().set_palette(64, retro_gradient(64, dac_color(63, 63, 0), dac_color(63, 63, 63)));
    screen().set_palette(128, retro_gradient(128, dac_color(63, 63, 63), dac_color(63, 63, 63)));
}

void firelogo::frame() {
    const auto pixels = screen().pixels();
    for (int y = 100; y < 130; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto offset = static_cast <std::size_t>(y * width + x);
            if (m_logo[offset] > pixels[offset]) {
                m_fire[offset] = static_cast <std::uint8_t>(retro_below(m_random, m_logo[offset]));
            }
        }
    }
    for (int x = 0; x < width; ++x) {
        if (retro_below(m_random, fire_chaos) == 0) {
            for (int y = height - fire_height; y < height; ++y) {
                m_fire[static_cast <std::size_t>(y * width + x)] = 255;
            }
        }
    }
    retro_gfx::blur_8(m_fire, 3, retro_gfx::blur_edges::wrap);
    // only the top of the flames shows: the fire's rows from the first, moved down by six
    std::copy_n(m_fire.begin(), (height - fire_height) * width, pixels.begin() + fire_height * width);
}

} // namespace

std::unique_ptr <effect_base> make_firelogo() {
    return std::make_unique <firelogo>();
}

} // namespace demoscene
