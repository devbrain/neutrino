#include "fires.hh"
#include "../../retro_gfx.hh"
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
    // Gradient: entries s to e - 1 from (r1, g1, b1) towards (r2, g2, b2), 6 bits a component
    void gradient(int s, int e, int r1, int g1, int b1, int r2, int g2, int b2);

    glibc_random m_random;
    std::vector <std::uint8_t> m_fire = std::vector <std::uint8_t>(width * height);
};

gardhage_fire::gardhage_fire()
    : screen_effect(retro_320x240, frame_start::clear) {
    gradient(0, 16, 0, 0, 0, 5, 0, 5);
    gradient(16, 32, 5, 0, 5, 0, 0, 12);
    gradient(32, 64, 0, 0, 12, 63, 0, 0);
    gradient(64, 128, 63, 0, 0, 63, 63, 0);
    gradient(128, 256, 63, 63, 63, 63, 63, 63);
}

void gardhage_fire::gradient(int s, int e, int r1, int g1, int b1, int r2, int g2, int b2) {
    for (int i = 0; i < e - s; ++i) {
        const float k = static_cast <float>(i) / static_cast <float>(e - s);
        const auto part = [k](int from, int to) {
            return static_cast <std::uint8_t>((static_cast <float>(from) + static_cast <float>(to - from) * k) * 4);
        };
        screen().set_palette_color(s + i, neutrino::color(part(r1, r2), part(g1, g2), part(b1, b2)));
    }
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
