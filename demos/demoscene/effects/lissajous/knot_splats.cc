#include "lissajous.hh"
#include "../../raster/draw_picture.hh"
#include "../../raster/pixel_passes.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/input/input_snapshot.hh>

#include <euler/core/types.hh>
#include <euler/vector/vector.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/// Which coordinate of a knot an equation gives.
enum class dimension {
    x,
    y,
    z
};

// The sample's seven curves, in its order: each of t (0 to 2π) and e, a turn added to x's
// angle. The sample is C, so its sin and cos are the double ones, whatever they are given.
[[nodiscard]] double dsin(double v) { return std::sin(v); }
[[nodiscard]] double dcos(double v) { return std::cos(v); }

float heart_knot(float t, float e, dimension d) {
    switch (d) {
        case dimension::x: return static_cast <float>(5.0 * (dsin(t + e) * dsin(t) * dsin(t)));
        case dimension::y:
            return static_cast <float>(4.0 * dcos(t) - 1.3 * dcos(2.0 * t) - 0.6 * dcos(3.0 * t) - 0.2 * dcos(4.0 * t));
        case dimension::z: return static_cast <float>(3.0 * dcos(t));
    }
    return 0;
}

float modified_2_9_knot(float t, float e, dimension d) {
    switch (d) {
        case dimension::x: return static_cast <float>(dcos(2 * t + e) + .25 * dcos(-7 * t));
        case dimension::y: return static_cast <float>(dsin(4 * t) + .25 * dsin(-17 * t));
        case dimension::z: return static_cast <float>(2 * .35 * dsin(9 * t) * dcos(t * 15));
    }
    return 0;
}

float inner_circulating_knot(float t, float e, dimension d) {
    switch (d) {
        case dimension::x: return static_cast <float>(dcos(4.f * t + e) + 0.875f * dcos(7.f * t));
        case dimension::y: return static_cast <float>(dsin(4.f * t) + 0.875f * dsin(7.f * t));
        case dimension::z: return static_cast <float>(2 * (.35f * dsin(12.f * t) - .15f * dsin(3.f * t)));
    }
    return 0;
}

float compound_triple_knot(float t, float e, dimension d) {
    switch (d) {
        case dimension::x: return static_cast <float>(.59 * dcos(t + e) + .3 * dcos(-2 * t) - .45 * dcos(-5 * t));
        case dimension::y: return static_cast <float>(.59 * dsin(t) + .3 * dsin(-2 * t) - .45 * dsin(-5 * t));
        case dimension::z: return static_cast <float>(2 * (.1 * dsin(9 * t) + .25 * dsin(6 * t)));
    }
    return 0;
}

float compound_quadruple_knot(float t, float e, dimension d) {
    switch (d) {
        case dimension::x: return static_cast <float>(.6 * dcos(t + e) + .25 * dcos(t - 3 * t) - .26 * dcos(9 * t));
        case dimension::y: return static_cast <float>(.6 * dsin(t) + .25 * dsin(t - 3 * t) - .26 * dsin(9 * t));
        case dimension::z: return static_cast <float>(.12 * dsin(16 * t) - .6 * dsin(4 * t));
    }
    return 0;
}

float three_twist_knot(float t, float e, dimension d) {
    switch (d) {
        case dimension::x: return static_cast <float>(dsin(3.f * t + .7f + e));
        case dimension::y: return static_cast <float>(dsin(2.f * t + .2f));
        case dimension::z: return static_cast <float>(dsin(7.f * t));
    }
    return 0;
}

float square_knot(float t, float e, dimension d) {
    switch (d) {
        case dimension::x: return static_cast <float>(dsin(3.f * t + .7f + e));
        case dimension::y: return static_cast <float>(dsin(5.f * t + 1.f));
        case dimension::z: return static_cast <float>(dsin(7.f * t));
    }
    return 0;
}

using equation = float (*)(float, float, dimension);

constexpr std::array <equation, 7> equations{
    heart_knot, modified_2_9_knot, inner_circulating_knot, compound_triple_knot, compound_quadruple_knot,
    three_twist_knot, square_knot};

/**
 * @brief A 3D knot drawn as additive splats in perspective, on a screen dimmed each frame so the
 *        splats leave trails.
 *
 * A knot is three functions of t from 0 to 2π, sampled at 8192 points, and the perspective's
 * factor 64/(1.7·z_min + z) of each point is worked out once a knot. Each frame the screen is
 * dimmed to 0.7 of each entry, over a palette lit from dark purple through red to near white, and
 * 1024 of the points, every eighth, starting one further on each frame so the dots slide along
 * the curve, are drawn at (160, 100) + factor·(x(t, θ), y(t)), θ the seconds added to the angle
 * of x's first term, so the figure turns. A dot is a 3x3 splat added to the screen, the sums
 * held to 255, so where dots cross they glow.
 *
 * Port notes: the knots are worked out in double, as the sample's C sin and cos are. K moves to
 * the next knot, which grows in again ten dots a frame, the sample's Space, Space being the
 * card's here; Enter stops and restarts the turning; A turns the dimming off, the screen then
 * cleared each frame, and on again.
 */
class knot_splats final : public screen_effect {
    static constexpr int width = mode_13h_framework.size.width;
    static constexpr int height = mode_13h_framework.size.height;

public:
    knot_splats();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(u, v) = (160, 100) + 64·(x(t, θ), y(t)) / (1.7·z_min + z(t)); c ← 0.7·c + splat";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "lissajou: seven 3D knots of additive splats in perspective, leaving phosphor trails.";
    }

private:
    static constexpr int resolution = 8;
    static constexpr int display_count = 1024;
    static constexpr int count = display_count * resolution;

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    // InitLissajouZLUT: the perspective's factor 64 / (1.7·lowest z + z) for each of the curve's points
    void init_z(std::size_t eq);
    void draw(float elapsed_time);
    void attenuate();

    std::vector <float> m_perspective = std::vector <float>(count);
    std::size_t m_equation = 0;
    bool m_pause_time = false;
    bool m_attenuate = true;
    int m_visible = 0;
    float m_time = 0;
    int m_advance = 0;
};

knot_splats::knot_splats()
    : screen_effect(mode_13h_framework, frame_start::keep) {
    screen().set_palette(0, lit_gradient(0, 255, euler::vec3f{0.1f, 0, 0.05f},
                                         euler::vec3f{0.8f, 0.2f, 0.2f},
                                         euler::vec3f{0.9f, 0.8f, 0.8f}, 1));
    init_z(0);
}

void knot_splats::init_z(std::size_t eq) {
    constexpr double tau = euler::constants <double>::two_pi;
    float lowest_z = 0;
    for (int i = 0; i < count; ++i) {
        const auto t = static_cast <float>(tau * static_cast <float>(i) / count);
        m_perspective[static_cast <std::size_t>(i)] = equations[eq](t, 0, dimension::z);
        lowest_z = std::min(lowest_z, m_perspective[static_cast <std::size_t>(i)]);
    }
    for (float& z : m_perspective) {
        z = 64.0f / (1.7f * lowest_z + z);
    }
    m_visible = 0;
}

void knot_splats::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::k)) {
        m_equation = (m_equation + 1) % equations.size();
        init_z(m_equation);
    }
    if (in.pressed(neutrino::key::return_key)) {
        m_pause_time = !m_pause_time;
    }
    if (in.pressed(neutrino::key::a)) {
        m_attenuate = !m_attenuate;
    }
}

void knot_splats::frame() {
    if (m_attenuate) {
        attenuate();
    } else {
        std::ranges::fill(screen().pixels(), std::uint8_t{0});
    }
    draw(static_cast <float>(milliseconds_since_start(time())));
}

void knot_splats::draw(float elapsed_time) {
    constexpr double tau = euler::constants <double>::two_pi;
    if (!m_pause_time) {
        m_time = static_cast <float>(static_cast <double>(elapsed_time) * 0.001);
    }
    const equation eq = equations[m_equation];
    ++m_advance;
    if (m_visible < display_count) {
        m_visible = std::min(m_visible + 10, display_count);
    }
    // a splat: each pixel of a 3x3 square added to the screen's, the sums held to 255
    static constexpr std::array <std::uint8_t, 9> splat{8, 8, 8, 16, 32, 16, 8, 16, 8};
    const auto video = screen().pixels();
    for (int k = 0; k < m_visible; ++k) {
        const int i = (m_advance + k * resolution) % count;
        const auto t = static_cast <float>(tau * static_cast <float>(i) / count);
        const float perspective = m_perspective[static_cast <std::size_t>(i)];
        const auto u = static_cast <int>(static_cast <float>(width / 2) + eq(t, m_time, dimension::x) * perspective);
        const auto v = static_cast <int>(static_cast <float>(height / 2) + eq(t, 0, dimension::y) * perspective);
        if (u >= 1 && v >= 1 && u < width - 1 && v < height - 1) {
            draw_picture(video, width, u - 1, v - 1, {3, 3, splat}, {.op = picture_op::add_saturated});
        }
    }
}

void knot_splats::attenuate() {
    static constexpr index_table seven_tenths = attenuate_table(7, 10);
    remap_indices(screen().pixels(), seven_tenths);
}

} // namespace

std::unique_ptr <effect_base> make_knot_splats() {
    return std::make_unique <knot_splats>();
}

} // namespace demoscene
