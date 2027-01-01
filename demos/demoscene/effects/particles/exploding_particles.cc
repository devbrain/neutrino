#include "particles.hh"
#include "../../raster/fire_blur.hh"
#include "../../raster/lines.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/screen_effect.hh"

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Particles under gravity on a blurred screen: explosions of 6000 dots fall and bounce,
 *        and the blur turns their trails into a glow.
 *
 * An explosion puts every particle at one random point, white, each moving at up to 5 pixels a
 * frame in a random direction. Each frame each particle is plotted and moves by its speed, and
 * its downward speed grows by 0.13. At the bottom or the top it bounces, its vertical speed
 * turned back at half and a quarter of its sideways speed left; at a side it turns back at half
 * speed, a quarter of the vertical left. From row 219 down it takes a random colour from yellow
 * to white. Then every pixel of the kept screen becomes the mean of the 4 about it, less 3, so
 * each dot leaves a trail that spreads and darkens through red to black.
 *
 * Port notes: particles.cpp by Johan Gardhage (retro-demoeffects). An explosion starts while a
 * count of tenths of seconds is a multiple of 15, which stays true for 6 frames at 60 frames a
 * second (7 for the first), so it starts that many times, at a new point each time, and the last
 * stands. A pixel the program would put past the screen's last row, from an explosion at
 * RANDOM(240) = 240, is not put.
 */
class exploding_particles final : public screen_effect {
    static constexpr int width = window_320x240.size.width;
    static constexpr int height = window_320x240.size.height;

public:
    exploding_particles();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "v.y += 0.13; at an edge v ← (-v/2 across, v/4 along); pixel ← mean of 4 - 3";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "particles.cpp: 6000 particles burst from a point every 1.5 s, fall, bounce off the edges and "
               "glow through a 4-pixel blur.";
    }

private:
    struct particle {
        euler::point2f position;
        euler::vec2f direction;
        int col;
    };

    void frame() override;
    void create_explosion();
    void draw_particles();

    static constexpr int count = 6000;
    static constexpr double gravity = 0.13;
    glibc_random m_random;
    std::array <particle, count> m_particles{};
    double m_frame_counter = 0;
};

exploding_particles::exploding_particles()
    : screen_effect(window_320x240, frame_start::keep) {
    for (int i = 0; i < 64; ++i) {
        screen().set_palette_color(i, dac_color(i, 0, 0));
    }
    for (int i = 64; i < 128; ++i) {
        screen().set_palette_color(i, dac_color(63, i - 64, 0));
    }
    for (int i = 128; i < 256; ++i) {
        screen().set_palette_color(i, dac_color(63, 63, (i - 128) >> 1));
    }
}

void exploding_particles::create_explosion() {
    const int x = random_scaled(m_random, width);
    const int y = random_scaled(m_random, height);
    for (particle& p : m_particles) {
        p.position.x = static_cast <float>(x);
        p.position.y = static_cast <float>(y);
        p.direction.x() = static_cast <float>(static_cast <double>(random_scaled(m_random, 5.0f)) - 1.5);
        p.direction.y() = static_cast <float>(static_cast <double>(random_scaled(m_random, 5.0f)) - 1.5);
        const float dist = random_scaled(m_random, 5.0f);
        float len = euler::length(p.direction);
        len = len == 0.0f ? 0.0f : static_cast <float>(1.0 / static_cast <double>(len));
        p.direction *= len * dist;
        p.col = 255;
    }
}

void exploding_particles::draw_particles() {
    const auto fb = screen().pixels();
    for (particle& p : m_particles) {
        // RETRO's put pixel: an explosion at x = 320 starts on the next row's first pixel
        draw_point_wrapped(fb, static_cast <int>(p.position.x), static_cast <int>(p.position.y),
                           static_cast <std::uint8_t>(p.col));
        p.position += p.direction;
        if (p.position.y > height - 1) {
            p.position.y = height - 1;
            p.direction.x() /= 4;
            p.direction.y() = -p.direction.y() / 2;
        } else if (p.position.y < 1) {
            p.position.y = 1;
            p.direction.x() /= 4;
            p.direction.y() = -p.direction.y() / 2;
        } else {
            p.direction.y() = static_cast <float>(static_cast <double>(p.direction.y()) + gravity);
        }
        if (p.position.x < 0) {
            p.position.x = 1;
            p.direction.x() = -p.direction.x() / 2;
            p.direction.y() /= 4;
        } else if (p.position.x > width - 1) {
            p.position.x = width - 1;
            p.direction.x() = -p.direction.x() / 2;
            p.direction.y() /= 4;
        }
        if (p.position.y >= 219) {
            p.col = random_scaled(m_random, 128) + 128;
        }
    }
}

void exploding_particles::frame() {
    const double deltatime = seconds_since_last_frame(time());
    m_frame_counter += deltatime * 10;
    const auto tenths = static_cast <int>(m_frame_counter);
    if (tenths % 15 == 0) {
        create_explosion();
    }
    draw_particles();
    mean_blur(screen().pixels(), blur_4_taps, 3, blur_edges::clamp);
}

} // namespace

std::unique_ptr <effect_base> make_exploding_particles() {
    return std::make_unique <exploding_particles>();
}

} // namespace demoscene
