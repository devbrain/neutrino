#include "metaballs.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/screen_effect.hh"

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/vector/vector.hh>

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
        euler::point2f at;
        euler::vec2f velocity;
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
        b.at.x = static_cast <float>(retro_below(m_random, width));
        b.at.y = static_cast <float>(retro_below(m_random, height));
        b.velocity.x() = retro_below(m_random, 2.0f);
        b.velocity.y() = retro_below(m_random, 2.0f);
        b.radius = static_cast <float>(retro_below(m_random, 10) + 10);
    }
}

void threshold_metaballs::frame() {
    const auto fb = screen().pixels();
    for (int y = 0; y < height; ++y) {
        const auto row = fb.subspan(static_cast <std::size_t>(y * width), static_cast <std::size_t>(width));
        for (int x = 0; x < width; ++x) {
            float sum = 0;
            const euler::point2f p(static_cast <float>(x), static_cast <float>(y));
            for (const ball& b : m_balls) {
                sum += 50 * b.radius / euler::distance(p, b.at);
            }
            if (sum >= threshold) {
                row[static_cast <std::size_t>(x)] = 255;
            }
        }
    }
    for (ball& b : m_balls) {
        if (b.at.x < 0 || b.at.x > width) {
            b.velocity.x() *= -1;
        }
        if (b.at.y < 0 || b.at.y > height) {
            b.velocity.y() *= -1;
        }
        b.at += b.velocity;
    }
}

} // namespace

std::unique_ptr <effect_base> make_threshold_metaballs() {
    return std::make_unique <threshold_metaballs>();
}

} // namespace demoscene
