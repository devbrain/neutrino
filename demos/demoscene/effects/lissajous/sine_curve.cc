#include "lissajous.hh"
#include "../../screen/screen_effect.hh"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief linedance2 by Johan Gardhage (retro-demoeffects): 360 dots on a curve of three sines
 *        of the dot's angle and the frame's, a degree on a frame, coloured from dark red through
 *        orange and yellow to near white by how far right they are.
 *
 * The program works in floats, as here; the 65th colour of the yellow-to-white ramp has a blue
 * of 256, which wraps to 0 in its byte, as it did.
 */
class sine_curve final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

public:
    sine_curve();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x = 160 + 50·sin(b + 2a) + 25·sin(a + 2b) - 50·sin(a + b), y = 120 + 20·sin(a + 2b) + "
               "15·sin(b + 2a) + 20·sin(a + b)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "linedance2.cpp: 360 dots on a curve of three sines that turns a degree a frame, shaded by x.";
    }

private:
    void frame() override;

    int m_a1 = 0;
};

sine_curve::sine_curve()
    : screen_effect(retro_320x240, frame_start::clear) {
    std::uint8_t r = 10;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    for (int i = 50; i < 95; ++i, ++r) {
        screen().set_palette_color(i, neutrino::color(static_cast <std::uint8_t>(r * 4), 0, 0));
    }
    for (int i = 95; i < 135; ++i, ++g) {
        screen().set_palette_color(i, neutrino::color(55 * 4, static_cast <std::uint8_t>(g * 4), 0));
    }
    for (int i = 135; i < 200; ++i, ++b) {
        screen().set_palette_color(i, neutrino::color(static_cast <std::uint8_t>(r * 4),
                                                      55 * 4,
                                                      static_cast <std::uint8_t>(b * 4)));
    }
}

void sine_curve::frame() {
    ++m_a1;
    const auto pixels = screen().pixels();
    for (int b1 = 0; b1 < 360; ++b1) {
        const auto a2 = static_cast <float>(m_a1 * std::numbers::pi / 180);
        const auto b2 = static_cast <float>(b1 * std::numbers::pi / 180);
        const float x = 160 + 50 * std::sin(b2 + a2 * 2) + 25 * std::sin(a2 + b2 * 2) - 50 * std::sin(a2 + b2);
        const float y = 120 + 20 * std::sin(a2 + b2 * 2) + 15 * std::sin(b2 + a2 * 2) + 20 * std::sin(a2 + b2);
        // x stays within 35 to 285 and y within 65 to 175: on the screen
        pixels[static_cast <std::size_t>(static_cast <int>(y) * width + static_cast <int>(x))] =
            static_cast <std::uint8_t>(50 + x / 2);
    }
}

} // namespace

std::unique_ptr <effect_base> make_sine_curve() {
    return std::make_unique <sine_curve>();
}

} // namespace demoscene
