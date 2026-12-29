#include "fires.hh"
#include "../../raster/retro_gfx.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"
#include "../../runtime/glibc_random.hh"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief fire by Johan Gardhage (retro-demoeffects): the plain fire. The bottom ten rows flare
 *        at random columns, an 8-pixel blur that wraps round the edges carries the heat up, and
 *        only the flames' top shows, through a palette from black by violet and blue to red,
 *        yellow and white.
 */
class gardhage_fire final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

public:
    gardhage_fire();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) ← (Σ c of 8 below and beside) / 8 - 3; bottom rows ← 255 at 1 in 6 columns";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "fire.cpp: flames from random flares at the bottom, carried up by an 8-pixel blur.";
    }

private:
    static constexpr int fire_height = 10;
    static constexpr int fire_chaos = 6;

    void frame() override;

    glibc_random m_random;
    std::vector <std::uint8_t> m_fire = std::vector <std::uint8_t>(width * height);
};

gardhage_fire::gardhage_fire()
    : screen_effect(retro_320x240, frame_start::clear) {
    screen().set_palette(0, retro_gradient(16, dac_color(0, 0, 0), dac_color(5, 0, 5)));
    screen().set_palette(16, retro_gradient(16, dac_color(5, 0, 5), dac_color(0, 0, 12)));
    screen().set_palette(32, retro_gradient(32, dac_color(0, 0, 12), dac_color(63, 0, 0)));
    screen().set_palette(64, retro_gradient(64, dac_color(63, 0, 0), dac_color(63, 63, 0)));
    screen().set_palette(128, retro_gradient(128, dac_color(63, 63, 63), dac_color(63, 63, 63)));
}

void gardhage_fire::frame() {
    for (int x = 0; x < width; ++x) {
        if (retro_below(m_random, fire_chaos) == 0) {
            for (int y = height - fire_height; y < height; ++y) {
                m_fire[static_cast <std::size_t>(y * width + x)] = 255;
            }
        }
    }
    retro_gfx::blur_8(m_fire, 3, retro_gfx::blur_edges::wrap);
    // only the top of the flames shows: the fire's rows from the first, moved down by ten
    std::copy_n(m_fire.begin(), (height - fire_height) * width, screen().pixels().begin() + fire_height * width);
}

} // namespace

std::unique_ptr <effect_base> make_gardhage_fire() {
    return std::make_unique <gardhage_fire>();
}

} // namespace demoscene
