#include "fires.hh"
#include "../../raster/fire_blur.hh"
#include "../../raster/pixel_passes.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief The plain fire: heat flared at random along the bottom and carried up by a blur that
 *        dims it.
 *
 * The fire is a screen of heat of its own. Each frame its bottom ten rows are set to 255 at one
 * column in six, chosen at random; then each pixel becomes the mean of eight around it, the two
 * beside it and the three under it on each of the next two rows, less 3, the taps wrapping round
 * the edges, so the heat rises and cools. The fire is shown ten rows down, so only the flames
 * above the flaring rows show, in colours from black by violet and blue to red, yellow and white.
 *
 * Port notes: fire.cpp by Johan Gardhage (retro-demoeffects).
 */
class eight_neighbour_fire final : public screen_effect {
    static constexpr int width = window_320x240.size.width;
    static constexpr int height = window_320x240.size.height;

public:
    eight_neighbour_fire();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) ← (Σ c of 8 below and beside) / 8 - 3; bottom rows ← 255 at 1 in 6 columns";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "fire.cpp: flames from random flares at the bottom, carried up by an 8-pixel blur.";
    }

private:
    static constexpr int fire_height = 10;
    static constexpr int flare_one_in = 6;

    void frame() override;

    glibc_random m_random;
    std::vector <std::uint8_t> m_fire = std::vector <std::uint8_t>(width * height);
};

eight_neighbour_fire::eight_neighbour_fire()
    : screen_effect(window_320x240, frame_start::clear) {
    screen().set_palette(0, truncated_gradient(16, dac_color(0, 0, 0), dac_color(5, 0, 5)));
    screen().set_palette(16, truncated_gradient(16, dac_color(5, 0, 5), dac_color(0, 0, 12)));
    screen().set_palette(32, truncated_gradient(32, dac_color(0, 0, 12), dac_color(63, 0, 0)));
    screen().set_palette(64, truncated_gradient(64, dac_color(63, 0, 0), dac_color(63, 63, 0)));
    screen().set_palette(128, truncated_gradient(128, dac_color(63, 63, 63), dac_color(63, 63, 63)));
}

void eight_neighbour_fire::frame() {
    flare_bottom(m_fire, fire_height, flare_one_in, m_random);
    mean_blur(m_fire, blur_8_taps, 3, blur_edges::wrap);
    // only the top of the flames shows: the fire's rows from the first, moved down by ten
    copy_rows(screen().pixels(), m_fire, width, fire_height);
}

} // namespace

std::unique_ptr <effect_base> make_eight_neighbour_fire() {
    return std::make_unique <eight_neighbour_fire>();
}

} // namespace demoscene
