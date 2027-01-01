#include "lissajous.hh"
#include "../../runtime/pascal_program.hh"
#include "../../runtime/turbo_pascal_real.hh"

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
 * @brief A chain of dots on sums of sines, drawn in ten shades a retrace, each further along the
 *        sines and brighter, so a bright head runs ahead of nine dimmer shades.
 *
 * Dot i of the 76 is at x = s1(x1 + 2i) + s2(x2 + 3i) + 60, y = s1(y1 + 3i) + s2(y2 + 2i), s1 and
 * s2 sine tables of two turns in 600 and 300 entries, and each retrace the four phases step on by
 * 3, 2, 2 and 3. Each retrace draws ten shades: shade j is the chain where it will be 5j retraces
 * on, in entry 18 + 5j of a grey-cyan ramp, and before each of its dots the chain's dot where the
 * chain is now is cleared. So a point of the path is drawn first by the brightest shade, then by
 * dimmer ones every five retraces as the chain comes on, and cleared when the chain reaches it.
 *
 * Port notes: the sines are rounded as Turbo Pascal's Reals, whose sine of π/6 is a half where a
 * double's is a hair under, so 49 times it rounds to 25, not 24; the program seeds the random
 * numbers and never asks for one.
 */
class dot_chain final : public pascal_program {
public:
    dot_chain();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P(i) = (s₁(x₁ + 2i) + s₂(x₂ + 3i) + 60, s₁(y₁ + 3i) + s₂(y₂ + 2i)), shade j 5j steps on";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PLOT: a chain of dots on four sines, ten shades of it a retrace, brightest ahead.";
    }

private:
    static constexpr int shade_step = 5;
    static constexpr int dot_count = 76;
    static constexpr int long_sine_length = 600;
    static constexpr int short_sine_length = 300;
    static constexpr int x1_step = 2;
    static constexpr int x2_step = 3;
    static constexpr int y1_step = 3;
    static constexpr int y2_step = 2;
    static constexpr int x1_speed = 3;
    static constexpr int x2_speed = 2;
    static constexpr int y1_speed = 2;
    static constexpr int y2_speed = 3;

    retrace_task run() override;

    std::array <std::uint8_t, long_sine_length> m_long_sine{};
    std::array <std::uint8_t, short_sine_length> m_short_sine{};
};

dot_chain::dot_chain() {
    // Reals of the software arithmetic: a sine of a half times 49 is 24.5, which rounds to 25
    using turbo_pascal::software_real;
    for (int i = 0; i < long_sine_length; ++i) {
        const double v =
            software_real(software_real(std::sin(i * (4 * euler::constants <double>::pi) / long_sine_length)) * 49);
        m_long_sine[static_cast <std::size_t>(i)] = static_cast <std::uint8_t>(std::lround(v) + 50);
    }
    for (int i = 0; i < short_sine_length; ++i) {
        const double v =
            software_real(software_real(std::sin(i * (4 * euler::constants <double>::pi) / short_sine_length)) * 39);
        m_short_sine[static_cast <std::size_t>(i)] = static_cast <std::uint8_t>(std::lround(v) + 50);
    }
}

retrace_task dot_chain::run() {
    set_mode_13h();
    for (int i = 0; i < 64; ++i) {
        screen().set_palette_color(i, dac_color(i / 3, i / 2, i / 2));
    }
    randomize();
    int x1 = 50;
    int x2 = 130;
    int y1 = 0;
    int y2 = 70;
    const auto s1 = [this](int i) {
        return static_cast <int>(m_long_sine[static_cast <std::size_t>(i % long_sine_length)]);
    };
    const auto s2 = [this](int i) {
        return static_cast <int>(m_short_sine[static_cast <std::size_t>(i % short_sine_length)]);
    };
    const auto pixels = screen().pixels();
    do {
        co_await wait_retrace();
        for (int j = 0; j < 10; ++j) {
            const int on = shade_step * j;
            for (int i = 0; i < dot_count; ++i) {
                const int clear_at = (s1(y1 + i * y1_step) + s2(y2 + i * y2_step)) * screen_width +
                                     s1(x1 + i * x1_step) + s2(x2 + i * x2_step) + 60;
                const int draw_at =
                    (s1(y1 + y1_speed * on + i * y1_step) + s2(y2 + y2_speed * on + i * y2_step)) * screen_width +
                    s1(x1 + x1_speed * on + i * x1_step) + s2(x2 + x2_speed * on + i * x2_step) + 60;
                pixels[static_cast <std::size_t>(clear_at)] = 0;
                pixels[static_cast <std::size_t>(draw_at)] = static_cast <std::uint8_t>(18 + 5 * j);
            }
        }
        x1 = (x1 + x1_speed) % long_sine_length;
        x2 = (x2 + x2_speed) % short_sine_length;
        y1 = (y1 + y1_speed) % long_sine_length;
        y2 = (y2 + y2_speed) % short_sine_length;
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_dot_chain() {
    return std::make_unique <dot_chain>();
}

} // namespace demoscene
