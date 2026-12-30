#include "particles.hh"
#include "../../raster/retro_gfx.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/screen_effect.hh"

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief particles.cpp by Johan Gardhage (retro-demoeffects): explosions of 6000 particles,
 *        falling and bouncing off the screen's edges, blurred so their trails glow.
 *
 * An explosion puts every particle at one random point, each moving at up to 5 pixels a frame
 * in a random direction. Each frame each particle is put at its place, moves, and falls by
 * 0.13 more; at the bottom or the top it bounces, half its vertical speed turned back and a
 * quarter of its sideways one left, and at a side it turns back at half speed, a quarter of the
 * other left. Near the bottom it turns a random yellow to white. The screen is then blurred by
 * the mean of the 4 pixels about each, less 3, and kept for the next frame.
 *
 * Explosions start when a count of tenths of seconds is a multiple of 15: a 1.5-second count,
 * true over 6 frames in a row at 60 frames a second (7 for the first, with its 0-second frame),
 * so each explosion starts that many times, all its particles put back at a new point each
 * time, and the last stands. A pixel the program would
 * put past the screen's last row, from an explosion at RANDOM(240) = 240, is not put.
 */
class exploding_particles final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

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
    : screen_effect(retro_320x240, frame_start::keep) {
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
    const int x = retro_below(m_random, width);
    const int y = retro_below(m_random, height);
    for (particle& p : m_particles) {
        p.position.x = static_cast <float>(x);
        p.position.y = static_cast <float>(y);
        p.direction.x() = static_cast <float>(static_cast <double>(retro_below(m_random, 5.0f)) - 1.5);
        p.direction.y() = static_cast <float>(static_cast <double>(retro_below(m_random, 5.0f)) - 1.5);
        const float dist = retro_below(m_random, 5.0f);
        float len = euler::length(p.direction);
        len = len == 0.0f ? 0.0f : static_cast <float>(1.0 / static_cast <double>(len));
        p.direction *= len * dist;
        p.col = 255;
    }
}

void exploding_particles::draw_particles() {
    const auto fb = screen().pixels();
    for (particle& p : m_particles) {
        const int index = static_cast <int>(p.position.y) * width + static_cast <int>(p.position.x);
        if (index >= 0 && index < width * height) {
            fb[static_cast <std::size_t>(index)] = static_cast <std::uint8_t>(p.col);
        }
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
            p.col = retro_below(m_random, 128) + 128;
        }
    }
}

void exploding_particles::frame() {
    const double deltatime = retro_deltatime(time());
    m_frame_counter += deltatime * 10;
    const auto tenths = static_cast <int>(m_frame_counter);
    if (tenths % 15 == 0) {
        create_explosion();
    }
    draw_particles();
    retro_gfx::mean_blur(screen().pixels(), retro_gfx::blur_4_taps, 3, retro_gfx::blur_edges::clamp);
}

} // namespace

std::unique_ptr <effect_base> make_exploding_particles() {
    return std::make_unique <exploding_particles>();
}

} // namespace demoscene
