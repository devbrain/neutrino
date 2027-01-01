#include "metaballs.hh"
#include "../../runtime/x86_conversion.hh"
#include "../../screen/screen_effect.hh"

#include <euler/angles/angle_ops.hh>
#include <euler/angles/degree.hh>
#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Lit metaballs: four balls' fields, r/d² each, summed per pixel and shaded through a
 *        palette that looks like light on a curved surface.
 *
 * Each ball has a strength r of 1000 to 10000 and moves on its own ellipse about the middle,
 * all driven by one angle that moves 100 degrees a second, a whole degree at a time. A pixel's
 * colour is 20 times the sum of r/d² over the balls, d its distance from a centre, held to 0 to
 * 255. The palette does the lighting: entry c is (63, 72, 128)·I + 350·I^130, held to 255, for
 * I = cos((255 - c)·π/512), which rises from 0 to 1 over the entries: a blue that brightens
 * towards the cores, where the sharp power I^130 adds a white highlight.
 *
 * Port notes: metaballs2.cpp by Johan Gardhage (retro-demoeffects). A pixel on a ball's very
 * centre has an infinite field, held to the brightest colour, as the program's was.
 */
class lit_metaballs final : public screen_effect {
    static constexpr int width = window_320x240.size.width;
    static constexpr int height = window_320x240.size.height;

public:
    lit_metaballs();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c = clamp(20·Σ rᵢ / |p - pᵢ|²), I = cos((255 - c)·π/512), rgb = (63, 72, 128)·I + 350·I¹³⁰";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "metaballs2.cpp: four metaballs on ellipses, lit by a palette with a specular highlight.";
    }

private:
    static constexpr int balls = 4;
    static constexpr int sine_values = 360;

    struct ball {
        euler::point2f at;
        float strength;
    };

    void frame() override;

    std::array <float, sine_values> m_sin{};
    std::array <float, sine_values> m_cos{};
    double m_degrees = 0;
};

// CLAMP256 as the library has it: below 0 is 0, above 255 is 255, else cut to an int.
std::uint8_t clamp256(double n) noexcept {
    return static_cast <std::uint8_t>(x86_clamp(n, 0, 255));
}

lit_metaballs::lit_metaballs()
    : screen_effect(window_320x240, frame_start::clear) {
    for (int i = 0; i < sine_values; ++i) {
        const double angle = euler::to_radians(euler::degree <double>(i)).value();
        m_sin[static_cast <std::size_t>(i)] = static_cast <float>(std::sin(angle));
        m_cos[static_cast <std::size_t>(i)] = static_cast <float>(std::cos(angle));
    }
    constexpr int light = 350;
    constexpr int highlight_exponent = 130;
    constexpr int ambient = 0;
    for (int i = 0; i < 256; ++i) {
        const double intensity = std::cos((255 - i) / 512.0 * euler::constants <double>::pi);
        const double shine = std::pow(intensity, highlight_exponent) * light;
        screen().set_palette_color(i, neutrino::color(clamp256(63 * ambient / 255.0 + 63 * intensity + shine),
                                                      clamp256(72 * ambient / 255.0 + 72 * intensity + shine),
                                                      clamp256(128 * ambient / 255.0 + 128 * intensity + shine)));
    }
}

void lit_metaballs::frame() {
    const double seconds = seconds_since_last_frame(time());
    m_degrees += seconds * 100;
    const auto f = static_cast <std::size_t>(static_cast <int>(m_degrees) % sine_values);
    const float c = m_cos[f];
    const float s = m_sin[f];
    const std::array <ball, balls> ring{{
        {{c * -100 + (width / 2), s * -10 + (height / 2)}, 1000},
        {{c * 10 + (width / 2), s * 60 + (height / 2)}, 4000},
        {{c * -130 + (width / 2), s * -80 + (height / 2)}, 7000},
        {{c * -80 + (width / 2), s * 70 + (height / 2)}, 10000},
    }};
    const auto pixels = screen().pixels();
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            float sum = 0;
            const euler::point2f p(static_cast <float>(x), static_cast <float>(y));
            for (const ball& b : ring) {
                sum += b.strength / euler::distance_squared(p, b.at);
            }
            pixels[static_cast <std::size_t>(y * width + x)] = clamp256(20 * sum);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_lit_metaballs() {
    return std::make_unique <lit_metaballs>();
}

} // namespace demoscene
