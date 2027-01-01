#include "sprites.hh"
#include "../../pictures/picture.hh"
#include "../../raster/circles.hh"
#include "../../raster/draw_picture.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <euler/core/types.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A snake of bobs: one ball drawn many times along a curve, each bob a fixed step further
 *        along the curve's sines than the one before.
 *
 * The curve is a sum of two sines in x and two in y, from tables of 4096 steps a turn: in frame n
 * bob k is at (sx(a·n + 57k) + sx(22n + 38k), sy(b·n + 29k) + sy(38n + 43k)), a and b random from
 * 16 to 32. Each frame the screen is cleared to teal and the bobs, shaded red balls of 32x32, are
 * drawn in order, each over those before it, their 0s left out. From the 52nd frame the snake has
 * two bobs and grows by one a frame until 1025 and 1024 alternate. R picks new a and b and starts
 * the count again.
 *
 * Port notes: bobs by Pierre-Jean Turpeau (oldskewlish). The sample's Space, which is the card's
 * here, is R.
 */
class bob_snake final : public screen_effect {
    static constexpr int width = mode_13h_framework.size.width;
    static constexpr int height = mode_13h_framework.size.height;

public:
    bob_snake();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "bob k at (sx(a·n + 57k) + sx(22n + 38k), sy(b·n + 29k) + sy(38n + 43k)), s(i) = c + c·sin(2πi/4096)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "bobs: a snake of shaded bobs on two sines in each axis, one more each frame up to about 1024.";
    }

private:
    static constexpr int sine_length = 4096;
    static constexpr int x_amplitude = width / 4 - 8;
    static constexpr int y_amplitude = height / 4 - 8;

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void init_bobs();

    glibc_random m_random;
    picture m_ball = radial_sprite(32, 32, 128, 3, 3);
    std::array <int, sine_length> m_sine_x{};
    std::array <int, sine_length> m_sine_y{};
    int m_frame = 0;
    int m_count = 1;
    int m_x_speed = 0;
    int m_y_speed = 0;
};

bob_snake::bob_snake()
    : screen_effect(mode_13h_framework, frame_start::keep) {
    screen().set_palette_color(0, neutrino::color(0x00, 0x8e, 0x8e));
    screen().set_palette(1, lit_gradient(1, 128, {0.3f, 0.1f, 0.1f}, {1.f, 0, 0},
                                         {1.f, 0.9f, 0.9f}, 10));
    // ConfigureIntSineLUT: bias + amplitude·sin, the angle in double, the result truncated
    for (int i = 0; i < sine_length; ++i) {
        const double s =
            std::sin(static_cast <float>(i) * euler::constants <double>::two_pi / static_cast <float>(sine_length));
        m_sine_x[static_cast <std::size_t>(i)] = static_cast <int>(x_amplitude + x_amplitude * s);
        m_sine_y[static_cast <std::size_t>(i)] = static_cast <int>(y_amplitude + y_amplitude * s);
    }
    init_bobs();
}

void bob_snake::init_bobs() {
    m_x_speed = random_between(m_random, 16, 32);
    m_y_speed = random_between(m_random, 16, 32);
    m_count = 1;
}

void bob_snake::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        init_bobs();
    }
}

void bob_snake::frame() {
    const auto video = screen().pixels();
    std::memset(video.data(), 0, video.size());
    // a wait before the first bob
    if (m_frame++ > 50) {
        if (m_count++ > 1024) {
            m_count = 1024;
        }
        int x1 = m_frame * m_x_speed;
        int y1 = m_frame * m_y_speed;
        int x2 = m_frame * 22;
        int y2 = m_frame * 38;
        for (int i = 0; i < m_count; ++i) {
            const auto at = [](int n) { return static_cast <std::size_t>(n % sine_length); };
            const int sx = m_sine_x[at(x1)] + m_sine_x[at(x2)];
            const int sy = m_sine_y[at(y1)] + m_sine_y[at(y2)];
            draw_picture(video, width, sx, sy, m_ball, {.op = picture_op::keyed, .key = 0});
            x1 += 57;
            y1 += 29;
            y2 += 43;
            x2 += 38;
        }
    } else {
        m_count = 1;
    }
}

} // namespace

std::unique_ptr <effect_base> make_bob_snake() {
    return std::make_unique <bob_snake>();
}

} // namespace demoscene
