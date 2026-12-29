#include "lissajous.hh"
#include "../../oldskewlish_gfx.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/input/input_snapshot.hh>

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
 * @brief lissajou by Pierre-Jean Turpeau (oldskewlish): seven 3D knots drawn as 1024 additive
 *        splats of 3x3 pixels in perspective, the dots sliding along the curve, the curve turning
 *        about its vertical axis with the time, and each frame the screen dimmed to 0.7 of
 *        itself, so the splats leave phosphor trails.
 *
 * K moves to the next knot, which grows in again ten dots a frame; Enter stops and restarts the
 * turning; A turns the dimming off, the screen then cleared each frame, and on again. The
 * sample's Space and Enter: Space is the card's here.
 */
class knot_splats final : public screen_effect {
    static constexpr int width = oldskewlish_x86.size.width;
    static constexpr int height = oldskewlish_x86.size.height;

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
    // InitLissajouZLUT: the perspective's divisions for each of the curve's points
    void init_z(std::size_t eq);
    void draw(float elapsed_time);
    void attenuate();

    std::vector <float> m_z = std::vector <float>(count);
    std::size_t m_equation = 0;
    bool m_pause_time = false;
    bool m_attenuate = true;
    int m_visible = 0;
    float m_time = 0;
    int m_advance = 0;
};

knot_splats::knot_splats()
    : screen_effect(oldskewlish_x86, frame_start::keep) {
    const std::vector <std::uint32_t> colors =
        oldskewlish_gfx::lighting_gradient(0, 255, oldskewlish_gfx::color3{0.1f, 0, 0.05f},
                                           oldskewlish_gfx::color3{0.8f, 0.2f, 0.2f},
                                           oldskewlish_gfx::color3{0.9f, 0.8f, 0.8f}, 1);
    for (std::size_t i = 0; i < colors.size(); ++i) {
        screen().set_palette_color(static_cast <int>(i), oldskewlish_gfx::to_color(colors[i]));
    }
    init_z(0);
}

void knot_splats::init_z(std::size_t eq) {
    constexpr double tau = 6.28318530717958647692;
    float zmin = 0;
    for (int i = 0; i < count; ++i) {
        const auto t = static_cast <float>(tau * static_cast <float>(i) / count);
        m_z[static_cast <std::size_t>(i)] = equations[eq](t, 0, dimension::z);
        zmin = std::min(zmin, m_z[static_cast <std::size_t>(i)]);
    }
    for (float& z : m_z) {
        z = 64.0f / (1.7f * zmin + z);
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
    draw(static_cast <float>(oldskewlish_milliseconds(time())));
}

void knot_splats::draw(float elapsed_time) {
    constexpr double tau = 6.28318530717958647692;
    if (!m_pause_time) {
        m_time = static_cast <float>(static_cast <double>(elapsed_time) * 0.001);
    }
    const equation eq = equations[m_equation];
    ++m_advance;
    if (m_visible < display_count) {
        m_visible = std::min(m_visible + 10, display_count);
    }
    const auto video = screen().pixels();
    const auto put = [&video](int o, int c) {
        const int sum = std::min(video[static_cast <std::size_t>(o)] + c, 255);
        video[static_cast <std::size_t>(o)] = static_cast <std::uint8_t>(sum);
    };
    for (int k = 0; k < m_visible; ++k) {
        const int i = (m_advance + k * resolution) % count;
        const auto t = static_cast <float>(tau * static_cast <float>(i) / count);
        const float z = m_z[static_cast <std::size_t>(i)];
        const auto u = static_cast <int>(static_cast <float>(width / 2) + eq(t, m_time, dimension::x) * z);
        const auto v = static_cast <int>(static_cast <float>(height / 2) + eq(t, 0, dimension::y) * z);
        if (u >= 1 && v >= 1 && u < width - 1 && v < height - 1) {
            const int o = u + v * width;
            put(o - 1 - width, 8);
            put(o - width, 8);
            put(o + 1 - width, 8);
            put(o - 1, 16);
            put(o, 32);
            put(o + 1, 16);
            put(o - 1 + width, 8);
            put(o + width, 16);
            put(o + 1 + width, 8);
        }
    }
}

void knot_splats::attenuate() {
    constexpr int factor = 7 * (1 << 16) / 10;     // 0.7 in 16.16
    for (std::uint8_t& c : screen().pixels()) {
        c = static_cast <std::uint8_t>((c * factor) >> 16);
    }
}

} // namespace

std::unique_ptr <effect_base> make_knot_splats() {
    return std::make_unique <knot_splats>();
}

} // namespace demoscene
