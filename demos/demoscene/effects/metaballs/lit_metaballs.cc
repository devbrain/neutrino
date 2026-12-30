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
 * @brief metaballs2.cpp by Johan Gardhage (retro-demoeffects): four balls of strength 1000 to
 *        10000 on fixed ellipses of one angle, their field r/d² added at every pixel and
 *        lit through a palette of a cosine and a sharp specular power of it.
 *
 * The angle moves 100 degrees a second, a whole degree at a time. A pixel on a ball's very
 * centre has an infinite field, clamped to the brightest colour, as the program's was.
 */
class lit_metaballs final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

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
        float r;
    };

    void frame() override;

    std::array <float, sine_values> m_sin{};
    std::array <float, sine_values> m_cos{};
    double m_frame_counter = 0;
};

// CLAMP256 as the library has it: below 0 is 0, above 255 is 255, else cut to an int.
std::uint8_t clamp256(double n) noexcept {
    return static_cast <std::uint8_t>(x86_clamp(n, 0, 255));
}

lit_metaballs::lit_metaballs()
    : screen_effect(retro_320x240, frame_start::clear) {
    for (int i = 0; i < sine_values; ++i) {
        const double angle = euler::to_radians(euler::degree <double>(i)).value();
        m_sin[static_cast <std::size_t>(i)] = static_cast <float>(std::sin(angle));
        m_cos[static_cast <std::size_t>(i)] = static_cast <float>(std::cos(angle));
    }
    constexpr int light = 350;
    constexpr int reflect = 130;
    constexpr int ambient = 0;
    for (int i = 0; i < 256; ++i) {
        const double intensity = std::cos((255 - i) / 512.0 * euler::constants <double>::pi);
        const double shine = std::pow(intensity, reflect) * light;
        screen().set_palette_color(i, neutrino::color(clamp256(63 * ambient / 255.0 + 63 * intensity + shine),
                                                      clamp256(72 * ambient / 255.0 + 72 * intensity + shine),
                                                      clamp256(128 * ambient / 255.0 + 128 * intensity + shine)));
    }
}

void lit_metaballs::frame() {
    const double deltatime = retro_deltatime(time());
    m_frame_counter += deltatime * 100;
    const auto f = static_cast <std::size_t>(static_cast <int>(m_frame_counter) % sine_values);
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
                sum += b.r / euler::distance_squared(p, b.at);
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
