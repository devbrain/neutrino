#include "line_dances.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/themes.hh"
#include "../../screen/retrace_clock.hh"

#include <neutrino/durations.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/color.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A line whose ends bounce round the screen, trailing the lines it was, the newest the
 *        brightest.
 *
 * At 70 steps a second each end moves by its velocity; an end that passes an edge is put back on
 * it, and that axis's speed is reversed and drawn again between 1.5 and 4.5 pixels a step, so the
 * figure never repeats. The last 96 lines are kept in a ring, and the last n of them drawn oldest
 * first, each in the theme's colour of the step it was made at, the colours running through 16
 * every 96 steps, and as bright as its place in the trail: the k-th oldest of n at k/n of its
 * colour, in 15 shades. The palette holds each colour in 16 shades, so a line's entry is its
 * colour times 16 plus its shade.
 *
 * After: the gallery's own, after the idea of the bouncing line of the arcade game Qix (Taito,
 * 1981); not a translation. + and - make the trail longer and shorter, from 8 to 96 lines; C
 * changes the theme and R starts again.
 */
class qix final : public canvas_effect {
public:
    qix();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "p += v; past an edge v = -sign(v)·U(1.5, 4.5); line k of n at k/n of its colour";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own Qix: a line whose ends bounce round the screen, trailing the lines it was in "
               "fading colours.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void set_theme();
    /// One step: the ends moved and the new line put at the trail's head
    void move();
    [[nodiscard]] float speed();

    struct end {
        euler::point2 <float> at;
        euler::vec2 <float> velocity;       // pixels a step
    };
    struct trail_line {
        neutrino::point a;
        neutrino::point b;
        int colour = 0;                     // 0 to colours - 1
    };

    static constexpr int max_trail = 96;
    static constexpr int min_trail = 8;
    static constexpr int colours = 16;      // a theme's colours, each in shades 1 to 15 of 16
    static constexpr int shades = 16;
    static constexpr int steps_a_colour = 6;
    static constexpr int themes = 3;

    retrace_clock m_steps{70};
    neutrino::random_generator m_random{35};
    std::array <end, 2> m_ends{};
    std::array <trail_line, max_trail> m_trail{};
    int m_head = 0;                         // the newest line's place in m_trail
    int m_made = 0;                         // lines made, up to max_trail
    int m_step = 0;
    float m_length = 48.0f;                 // the trail's lines, + and - moving it
    int m_theme = 0;                        // 0 the hue wheel, 1 orange to gold, 2 pale blue
};

qix::qix() {
    set_theme();
    reset();
}

float qix::speed() {
    return m_random.between(1.5f, 4.5f);
}

void qix::reset() {
    const neutrino::dim size = canvas().size();
    for (end& tip : m_ends) {
        tip.at = euler::point2 <float>{m_random.between(0.0f, static_cast <float>(size.width - 1)),
                                     m_random.between(0.0f, static_cast <float>(size.height - 1))};
        tip.velocity = {m_random.chance(0.5f) ? speed() : -speed(), m_random.chance(0.5f) ? speed() : -speed()};
    }
    m_head = 0;
    m_made = 0;
    m_step = 0;
}

void qix::set_theme() {
    const auto colour = [this](int c) -> neutrino::color {
        const float t = static_cast <float>(c) / static_cast <float>(colours);
        switch (m_theme) {
            case 1:
                return red_gold_ramp(0.45f + 0.55f * euler::abs(1.0f - 2.0f * t));
            case 2:
                return neutrino::color(static_cast <std::uint8_t>(60.0f + 120.0f * t),
                                       static_cast <std::uint8_t>(150.0f + 105.0f * t), 255);
            default:
                return hue_wheel(t);
        }
    };
    for (int c = 0; c < colours; ++c) {
        const neutrino::color full = colour(c);
        for (int s = 0; s < shades; ++s) {
            const auto shade = [s](std::uint8_t v) {
                return static_cast <std::uint8_t>(v * s / (shades - 1));
            };
            canvas().set_palette_color(c * shades + s, neutrino::color(shade(full.r), shade(full.g), shade(full.b)));
        }
    }
}

void qix::move() {
    const neutrino::dim size = canvas().size();
    const std::array <float, 2> last{static_cast <float>(size.width - 1), static_cast <float>(size.height - 1)};
    for (end& tip : m_ends) {
        tip.at += tip.velocity;
        for (std::size_t axis = 0; axis < 2; ++axis) {
            float& p = axis == 0 ? tip.at.x : tip.at.y;
            float& v = axis == 0 ? tip.velocity.x() : tip.velocity.y();
            if (p < 0.0f || p > last[axis]) {
                p = euler::clamp(p, 0.0f, last[axis]);
                v = p == 0.0f ? speed() : -speed();
            }
        }
    }
    m_head = (m_head + 1) % max_trail;
    m_made = euler::min(m_made + 1, max_trail);
    const auto point = [](euler::point2 <float> p) {
        return neutrino::point{static_cast <int>(p.x), static_cast <int>(p.y)};
    };
    m_trail[static_cast <std::size_t>(m_head)] = {point(m_ends[0].at), point(m_ends[1].at),
                                                  (m_step / steps_a_colour) % colours};
    ++m_step;
}

void qix::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, themes);
        set_theme();
    }
    if (in.pressed(neutrino::key::r)) {
        reset();
    }
    m_length = euler::clamp(m_length + 40.0f * delta * held_plus_minus(in), static_cast <float>(min_trail),
                            static_cast <float>(max_trail));
    for (int i = m_steps.advance(neutrino::sim_duration(delta)); i > 0; --i) {
        move();
    }
}

void qix::draw() {
    canvas().clear(0);
    const int length = euler::min(static_cast <int>(m_length), m_made);
    for (int k = 1; k <= length; ++k) {
        const trail_line& l = m_trail[static_cast <std::size_t>((m_head - length + k + max_trail) % max_trail)];
        const int shade = euler::max(1, (shades - 1) * k / length);
        canvas().draw_line(l.a, l.b, static_cast <std::uint8_t>(l.colour * shades + shade));
    }
}

} // namespace

std::unique_ptr <effect_base> make_qix() {
    return std::make_unique <qix>();
}

} // namespace demoscene
