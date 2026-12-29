#include "metaballs.hh"
#include "../../screen/screen_effect.hh"
#include "../../runtime/glibc_random.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief metaballs.cpp by Johan Gardhage (retro-demoeffects): five balls of radius 10 to 19 move
 *        and bounce, and every pixel where their field reaches the threshold is white.
 *
 * A ball's field at a pixel is 50 times its radius over the pixel's distance from it; the balls
 * start where the random numbers put them -- from seed 1, where the library seeds with the time
 * -- and turn back once past an edge.
 */
class threshold_metaballs final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

public:
    threshold_metaballs();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "Σ 50·r_i / |p - p_i| ≥ 50 → white";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "metaballs.cpp: five balls bouncing about, every pixel white where their summed field, a "
               "radius over a distance each, reaches the threshold.";
    }

private:
    struct ball {
        float x, y;
        float vx, vy;
        float radius;
    };

    void frame() override;

    static constexpr float threshold = 50;
    glibc_random m_random;
    std::array <ball, 5> m_balls{};
};

threshold_metaballs::threshold_metaballs()
    : screen_effect(retro_320x240, frame_start::clear) {
    screen().set_palette_color(255, neutrino::color(255, 255, 255));
    for (ball& b : m_balls) {
        b.x = static_cast <float>(retro_below(m_random, width));
        b.y = static_cast <float>(retro_below(m_random, height));
        b.vx = retro_below(m_random, 2.0f);
        b.vy = retro_below(m_random, 2.0f);
        b.radius = static_cast <float>(retro_below(m_random, 10) + 10);
    }
}

void threshold_metaballs::frame() {
    const auto fb = screen().pixels();
    for (int y = 0; y < height; ++y) {
        const auto row = fb.subspan(static_cast <std::size_t>(y * width), static_cast <std::size_t>(width));
        for (int x = 0; x < width; ++x) {
            float sum = 0;
            for (const ball& b : m_balls) {
                const float a = static_cast <float>(x) - b.x;
                const float c = static_cast <float>(y) - b.y;
                sum += 50 * b.radius / std::sqrt(a * a + c * c);
            }
            if (sum >= threshold) {
                row[static_cast <std::size_t>(x)] = 255;
            }
        }
    }
    for (ball& b : m_balls) {
        if (b.x < 0 || b.x > width) {
            b.vx *= -1;
        }
        if (b.y < 0 || b.y > height) {
            b.vy *= -1;
        }
        b.x += b.vx;
        b.y += b.vy;
    }
}

} // namespace

std::unique_ptr <effect_base> make_threshold_metaballs() {
    return std::make_unique <threshold_metaballs>();
}

} // namespace demoscene
