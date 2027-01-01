#include "bounces.hh"
#include "../../raster/circles.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/screen_effect.hh"

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/vector/vector.hh>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A jelly ball: its semi-axes are its mass plus and minus one stretch e, which a spring
 *        drives, so it flattens on the floor and wobbles in the air.
 *
 * The ball is m + e wide and m - e high, m = 50, in semi-axes. Time runs at 50 units a second.
 * In the air the ball gains 0.1 pixels a unit of downward speed each unit, drifts sideways
 * between the walls, and for the 150 units after it leaves the floor e = e₀·exp(-6t)·cos(16πt),
 * t the fraction of them gone by: a damped wobble. When it reaches the floor going down, e₀
 * becomes v·m/k, v its speed and k = 12 the stiffness, and for π·√(m/k) units e is eased by
 * -r(r - 2), r the fraction of them gone, from how far the ball had passed the floor to e₀, its
 * bottom held on the floor; then it leaves upwards at a random 4.5 to 6.2 pixels a unit. Each
 * frame the top half of the screen is cleared to one teal and the bottom to a darker one, and
 * the ball drawn as a grey shadow 10 pixels right and 3 up, its orange body and its light
 * outline, by the midpoint ellipse's steps.
 *
 * Port notes: bball by Pierre-Jean Turpeau (oldskewlish); its state machine is the ball's state
 * here. The ellipses are drawn as the x86 framework draws them, the fills a row pair at a time,
 * the outline a pixel at a time, clipped to the screen; its maths is C's, floats with exp, cos
 * and sqrt in doubles.
 */
class jelly_ball final : public screen_effect {
    static constexpr int width = mode_13h_framework.size.width;
    static constexpr int height = mode_13h_framework.size.height;

public:
    jelly_ball();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "r = m ± e, e = e₀·exp(-6t)·cos(16πt) in the air, eased to v·m/k on the floor for π·√(m/k)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "bball: a jelly ball bouncing for ever, flattening on the floor and wobbling as it rises.";
    }

private:
    enum class state {
        bounce_up_and_down,
        compress
    };

    void frame() override;
    void update_ball(float elapsed_time);
    void animate_spring();
    void move_ball();
    void draw_ellipse(int x_origin, int y_origin, int a, int b, std::uint8_t color);
    void draw_ellipse_outline(int x_origin, int y_origin, int a, int b, std::uint8_t color);

    glibc_random m_random;
    state m_state = state::bounce_up_and_down;
    euler::point2f m_pos{static_cast <float>(width / 2), 80};
    euler::vec2f m_velocity{0.5f, 0};
    euler::vec2f m_acceleration{0, 0.1f};
    euler::vec2f m_radius{50, 50};             // the semi-axes
    float m_mass = 50;
    float m_time_step = 0;
    float m_stiffness = 12.0f;
    float m_elasticity = 0;
    float m_max_elasticity = 0;
    float m_duration_time = 0;
    float m_elapsed_time = 0;
    float m_last_time = 0;
};

jelly_ball::jelly_ball()
    : screen_effect(mode_13h_framework, frame_start::keep) {
    // the sample sets a grey ramp first, which none of its pixels shows
    screen().set_palette_color(0, neutrino::color(0x20, 0x6d, 0x7b));
    screen().set_palette_color(1, neutrino::color(0x01, 0x5a, 0x6b));
    screen().set_palette_color(2, neutrino::color(0xff, 0x7c, 0x00));
    screen().set_palette_color(3, neutrino::color(0xff, 0xb7, 0x73));
    screen().set_palette_color(4, neutrino::color(0x30, 0x30, 0x30));
}

void jelly_ball::frame() {
    const auto pixels = screen().pixels();
    std::fill_n(pixels.begin(), width * (height >> 1), std::uint8_t{0});
    std::fill(pixels.begin() + width * (height >> 1), pixels.end(), std::uint8_t{1});
    const std::uint32_t milliseconds = milliseconds_since_start(time());
    update_ball(static_cast <float>(static_cast <double>(static_cast <float>(milliseconds)) * 0.05));
    draw_ellipse(static_cast <int>(m_pos.x + 10), static_cast <int>(m_pos.y - 3), static_cast <int>(m_radius.x()),
                 static_cast <int>(m_radius.y()), 4);
    draw_ellipse(static_cast <int>(m_pos.x), static_cast <int>(m_pos.y), static_cast <int>(m_radius.x()),
                 static_cast <int>(m_radius.y()), 2);
    draw_ellipse_outline(static_cast <int>(m_pos.x), static_cast <int>(m_pos.y), static_cast <int>(m_radius.x()),
                         static_cast <int>(m_radius.y()), 3);
}

void jelly_ball::update_ball(float elapsed_time) {
    m_time_step = elapsed_time - m_last_time;
    m_elapsed_time += m_time_step;
    if (m_state == state::bounce_up_and_down) {
        animate_spring();
        move_ball();
        if (m_velocity.y() > 0 && m_pos.y + m_radius.y() >= height - 1) {
            // the compression's parameters
            m_state = state::compress;
            m_elapsed_time = 0;
            m_max_elasticity = m_velocity.y() * m_mass / m_stiffness;
            const double period = euler::constants <double>::pi * std::sqrt(static_cast <double>(m_mass / m_stiffness));
            m_duration_time = static_cast <float>(period);
            m_elasticity = m_pos.y + m_radius.y() - (height - 1);
            m_radius.x() = m_mass + m_elasticity;
            m_radius.y() = m_mass - m_elasticity;
        }
    } else {
        const float ratio = m_elapsed_time / m_duration_time;
        const float eased = -ratio * (ratio - 2);
        const float elasticity = m_elasticity + (m_max_elasticity - m_elasticity) * eased;
        m_radius.x() = m_mass + elasticity;
        m_radius.y() = m_mass - elasticity;
        m_pos.y = (height - 1) - m_radius.y();
        if (m_elapsed_time >= m_duration_time) {
            // the stretch up: a speed that keeps the bounces going for ever
            m_velocity.y() = -random_between(m_random, 4.5f, 6.2f);
            m_elapsed_time = 0;
            m_duration_time = 150;
            m_state = state::bounce_up_and_down;
        }
    }
    m_last_time = elapsed_time;
}

void jelly_ball::animate_spring() {
    float elasticity = 0;
    if (m_elapsed_time < m_duration_time) {
        const float t = m_elapsed_time / m_duration_time;
        elasticity = static_cast <float>(static_cast <double>(m_max_elasticity) *
                                         std::exp(static_cast <double>(-t * 6)) *
                                         std::cos(8 * euler::constants <double>::two_pi * static_cast <double>(t)));
    }
    m_radius.x() = m_mass + elasticity;
    m_radius.y() = m_mass - elasticity;
}

void jelly_ball::move_ball() {
    m_velocity += m_acceleration * m_time_step;
    m_pos += m_velocity * m_time_step;
    if (m_velocity.x() > 0 && m_pos.x + m_radius.x() >= width - 1) {
        m_pos.x = width - 1 - m_radius.x();
        m_velocity.x() = -m_velocity.x();
    } else if (m_velocity.x() < 0 && m_pos.x - m_radius.x() <= 0) {
        m_pos.x = m_radius.x();
        m_velocity.x() = -m_velocity.x();
    }
}

// The two octants, from the top to the top right and from the right to the top right, as the
// framework steps them; the filled one draws its rows where the top octant steps down.
void jelly_ball::draw_ellipse(int x_origin, int y_origin, int a, int b, std::uint8_t color) {
    const auto pixels = screen().pixels();
    const auto row = [pixels, color](int left, int y, int length) {
        std::fill_n(pixels.begin() + y * width + left, length, color);
    };
    const int a_squared = a * a;
    const int b_squared = b * b;
    const int two_a_squared = 2 * a_squared;
    const int two_b_squared = 2 * b_squared;
    {
        int x = 0;
        int y = b;
        int two_x_b_squared = 0;
        int two_y_a_squared = y * two_a_squared;
        int error = -y * a_squared;
        while (two_x_b_squared <= two_y_a_squared) {
            x += 1;
            two_x_b_squared += two_b_squared;
            error += two_x_b_squared - b_squared;
            if (error >= 0) {
                y -= 1;
                fill_mirrored_rows(x_origin, y_origin, x, y, width, height, row);
                two_y_a_squared -= two_a_squared;
                error -= two_y_a_squared;
            }
        }
    }
    {
        int x = a;
        int y = 0;
        int two_x_b_squared = x * two_b_squared;
        int two_y_a_squared = 0;
        int error = -x * b_squared;
        while (two_x_b_squared > two_y_a_squared) {
            fill_mirrored_rows(x_origin, y_origin, x, y, width, height, row);
            y += 1;
            two_y_a_squared += two_a_squared;
            error += two_y_a_squared - a_squared;
            if (error >= 0) {
                x -= 1;
                two_x_b_squared -= two_b_squared;
                error -= two_x_b_squared;
            }
        }
    }
}

void jelly_ball::draw_ellipse_outline(int x_origin, int y_origin, int a, int b, std::uint8_t color) {
    const auto plot = [this, color](int x, int y) { screen().draw_point(x, y, color); };
    const int a_squared = a * a;
    const int b_squared = b * b;
    const int two_a_squared = 2 * a_squared;
    const int two_b_squared = 2 * b_squared;
    {
        int x = 0;
        int y = b;
        int two_x_b_squared = 0;
        int two_y_a_squared = y * two_a_squared;
        int error = -y * a_squared;
        while (two_x_b_squared <= two_y_a_squared) {
            plot_mirrored(x_origin, y_origin, x, y, plot);
            x += 1;
            two_x_b_squared += two_b_squared;
            error += two_x_b_squared - b_squared;
            if (error >= 0) {
                y -= 1;
                two_y_a_squared -= two_a_squared;
                error -= two_y_a_squared;
            }
        }
    }
    {
        int x = a;
        int y = 0;
        int two_x_b_squared = x * two_b_squared;
        int two_y_a_squared = 0;
        int error = -x * b_squared;
        while (two_x_b_squared > two_y_a_squared) {
            plot_mirrored(x_origin, y_origin, x, y, plot);
            y += 1;
            two_y_a_squared += two_a_squared;
            error += two_y_a_squared - a_squared;
            if (error >= 0) {
                x -= 1;
                two_x_b_squared -= two_b_squared;
                error -= two_x_b_squared;
            }
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_jelly_ball() {
    return std::make_unique <jelly_ball>();
}

} // namespace demoscene
