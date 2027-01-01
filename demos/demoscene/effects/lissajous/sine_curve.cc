#include "lissajous.hh"
#include "../../screen/screen_effect.hh"

#include <euler/angles/angle_ops.hh>
#include <euler/angles/degree.hh>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A curve of dots: 360 dots on sums of three sines of the dot's angle and the frame's, the
 *        frame's a degree more each frame, so the curve moves and changes shape.
 *
 * Dot b of a frame a, both in degrees, is at x = 160 + 50·sin(b + 2a) + 25·sin(a + 2b) -
 * 50·sin(a + b) and y = 120 + 20·sin(a + 2b) + 15·sin(b + 2a) + 20·sin(a + b), on a screen cleared
 * each frame, in entry 50 + x/2: dark red through orange and yellow to near white from left to
 * right.
 *
 * Port notes: the program works in floats, as here; the 65th colour of the yellow-to-white ramp
 * has a blue of 256, which wraps to 0 in its byte, as it did.
 */
class sine_curve final : public screen_effect {
    static constexpr int width = window_320x240.size.width;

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

    int m_frame_degrees = 0;
};

sine_curve::sine_curve()
    : screen_effect(window_320x240, frame_start::clear) {
    std::uint8_t r = 10;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    for (int i = 50; i < 95; ++i, ++r) {
        screen().set_palette_color(i, dac_color(r, 0, 0));
    }
    for (int i = 95; i < 135; ++i, ++g) {
        screen().set_palette_color(i, dac_color(55, g, 0));
    }
    for (int i = 135; i < 200; ++i, ++b) {
        screen().set_palette_color(i, dac_color(r, 55, b));
    }
}

void sine_curve::frame() {
    ++m_frame_degrees;
    const auto pixels = screen().pixels();
    const auto centre_x = static_cast <float>(screen().centre().x);
    const auto centre_y = static_cast <float>(screen().centre().y);
    for (int dot_degrees = 0; dot_degrees < 360; ++dot_degrees) {
        const auto a = static_cast <float>(euler::to_radians(euler::degree <double>(m_frame_degrees)).value());
        const auto b = static_cast <float>(euler::to_radians(euler::degree <double>(dot_degrees)).value());
        const float x = centre_x + 50 * std::sin(b + a * 2) + 25 * std::sin(a + b * 2) - 50 * std::sin(a + b);
        const float y = centre_y + 20 * std::sin(a + b * 2) + 15 * std::sin(b + a * 2) + 20 * std::sin(a + b);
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
