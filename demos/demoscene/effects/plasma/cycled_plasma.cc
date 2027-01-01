#include "plasmas.hh"
#include "../../screen/screen_effect.hh"

#include <euler/core/types.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A palette-cycled plasma: four sines summed once into a table, then moved only by
 *        adding a count to every pixel's palette index.
 *
 * At the start, each pixel's value is 128 + 32·(sin(x/32) + sin(y/16) + sin((x + y)/32) +
 * sin(r/16)), r its distance from the top left corner. Each frame shows (value + n) mod 256, n
 * rising 200 a second, so the pattern stays still while its colours flow through it. The
 * palette's red, green and blue are sines 64, 128 and 256 entries long, so the colours never
 * jump where the index wraps from 255 to 0.
 *
 * Port notes: plasma2.cpp by Johan Gardhage (retro-demoeffects).
 */
class cycled_plasma final : public screen_effect {
    static constexpr int width = window_320x240.size.width;
    static constexpr int height = window_320x240.size.height;

public:
    cycled_plasma();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) = 128 + 32·(sin(x/32) + sin(y/16) + sin((x + y)/32) + sin(r/16)) + 200t";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "plasma2.cpp: a plasma of four sines made once, moved by cycling the colours through it.";
    }

private:
    void frame() override;

    std::vector <unsigned> m_plasma = std::vector <unsigned>(width * height);
    double m_frame = 0;
};

cycled_plasma::cycled_plasma()
    : screen_effect(window_320x240, frame_start::clear) {
    constexpr double pi = euler::constants <double>::pi;
    for (int i = 0; i < 256; ++i) {
        const auto wave = [i](double period) {
            const double wave_at = 128.0 + 128 * std::sin(static_cast <float>(pi) * i / period);
            return static_cast <std::uint8_t>(static_cast <int>(wave_at));
        };
        screen().set_palette_color(i, neutrino::color(wave(32.0), wave(64.0), wave(128.0)));
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const double r = euler::length(euler::vec2d(x, y));
            const auto color = static_cast <int>((128.0 + (128.0 * std::sin(x / 32.0)) + 128.0 +
                                                  (128.0 * std::sin(y / 16.0)) + 128.0 +
                                                  (128.0 * std::sin((x + y) / 32.0)) + 128.0 +
                                                  (128.0 * std::sin(r / 16.0))) / 4);
            m_plasma[static_cast <std::size_t>(y * width + x)] = static_cast <unsigned>(color);
        }
    }
}

void cycled_plasma::frame() {
    const double deltatime = seconds_since_last_frame(time());
    m_frame += deltatime * 200;
    const auto pixels = screen().pixels();
    for (std::size_t i = 0; i < m_plasma.size(); ++i) {
        const int color = static_cast <int>((m_plasma[i] + static_cast <unsigned>(static_cast <int>(m_frame))) % 256);
        pixels[i] = static_cast <std::uint8_t>(color);
    }
}

} // namespace

std::unique_ptr <effect_base> make_cycled_plasma() {
    return std::make_unique <cycled_plasma>();
}

} // namespace demoscene
