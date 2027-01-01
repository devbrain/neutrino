#include "plasmas.hh"
#include "../../gallery/keys.hh"
#include "../../geometry/fixed16.hh"
#include "../../geometry/sine_table.hh"
#include "../../runtime/millisecond_timeline.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <euler/core/types.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A plasma of four sines under palettes that fade from one to the next.
 *
 * Each pixel sums sin(t1 + 0.02y) + sin(t2 + 0.03y + p4/2) + sin(p3 + p4/4) + sin(p4), with
 * p3 = t3 + 0.01x and p4 = t4 + 0.02x, and shows 128 + 64 times the sum as a byte; t1 to t4 are
 * sines of the time, so the waves sway. Three versions draw that sum: in fixed point with the
 * sine table interpolated, in fixed point from the bare table, and in floats; the fourth draws
 * moving, turning and round stripes instead. Four palettes take turns: from the third second
 * on, every 2.5 s the palette fades into the next over half a second, and at the thirteenth
 * second the time goes back to the third, so the round repeats.
 *
 * Port notes: plasma by Pierre-Jean Turpeau (oldskewlish). The fixed-point versions keep the
 * program's steps: their angles go on by fractions added to ints, so those still positive do not
 * move with the smaller steps, and the sums shift as unsigned. V moves to the next version, as
 * the program's Space did: Space is the card's here.
 */
class palette_fade_plasma final : public screen_effect {
    static constexpr int width = mode_13h_framework.size.width;
    static constexpr int height = mode_13h_framework.size.height;

public:
    palette_fade_plasma();

    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    static constexpr int sine_period_bits = 9;
    static constexpr int sine_period = 1 << sine_period_bits;
    static constexpr int sine_pi = sine_period / 2;
    static constexpr int sine_value_bits = 12;
    static constexpr int sine_value_range = 1 << sine_value_bits;
    // the steps the fixed-point versions add to their int angles
    static constexpr double step_1 = sine_pi / euler::constants <double>::pi * 0.01;
    static constexpr double step_2 = sine_pi / euler::constants <double>::pi * 0.02;
    static constexpr double step_3 = sine_pi / euler::constants <double>::pi * 0.03;

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    // the timeline: AnimateTimeline's fades and its jump back to the third second
    void animate_timeline(std::uint32_t system_time);
    [[nodiscard]] int sine(int angle) const noexcept {
        return m_sine[static_cast <std::size_t>(angle & (sine_period - 1))];
    }
    // IntLUTFixedPointLerp on the sine table, for an angle with 16 bits of fraction
    [[nodiscard]] int lerp_sine(std::uint32_t angle) const noexcept;
    // FloatToFP16 of the time over 100, past an int's range after 55 minutes as x86 converts it
    [[nodiscard]] std::uint32_t fixed_point_time() const noexcept {
        return static_cast <std::uint32_t>(to_fixed16(m_elapsed_time / 100).bits());
    }
    void draw_fixed_point_lerp_plasma();
    void draw_fixed_point_plasma();
    void draw_sine_plasma();
    void draw_complexe_plasma();
    void draw_fixed_point(int t1, int t2, int t3, int t4);

    std::array <int, sine_period + 1> m_sine{};
    palette_colors m_palette_1{};
    palette_colors m_palette_2{};
    palette_colors m_palette_3{};
    palette_colors m_palette_4{};
    millisecond_timeline m_timeline;
    float m_elapsed_time = 0;
    enum class version { fixed_point_interpolated, fixed_point, floats, stripes, count };
    version m_version = version::fixed_point_interpolated;
};

palette_fade_plasma::palette_fade_plasma()
    : screen_effect(mode_13h_framework, frame_start::keep) {
    const auto make = [](const auto& gradients) {
        palette_colors colors{};
        for (const auto& [from_index, from_rgb, to_index, to_rgb] : gradients) {
            const auto part = linear_gradient(from_index, from_rgb, to_index, to_rgb);
            std::ranges::copy(part, colors.begin() + from_index);
        }
        return colors;
    };
    struct gradient {
        int from_index;
        std::uint32_t from_rgb;
        int to_index;
        std::uint32_t to_rgb;
    };
    const auto p2 = cosine_gradient(
        0, 255, {{{0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {1.0f, 1.0f, 0.5f}, {0.8f, 0.9f, 0.3f}}});
    std::ranges::copy(p2, m_palette_2.begin());
    m_palette_3 = make(std::array <gradient, 3>{{
        {0, 0x40e0d0, 85, 0xff8c00}, {85, 0xff8c00, 170, 0xff0080}, {171, 0xff0080, 255, 0x40e0d0}}});
    m_palette_4 = make(std::array <gradient, 2>{{{0, 0xff00ff, 127, 0x02fdff}, {128, 0x02fdff, 255, 0xff00ff}}});
    m_palette_1 = make(std::array <gradient, 4>{{{0, 0xff007b, 80, 0xffc2f6}, {81, 0xffc2f6, 127, 0xfffa5a},
                                                 {128, 0xfffa5a, 180, 0xffca00}, {181, 0xffca00, 255, 0xff007b}}});
    screen().set_palette(0, m_palette_1);
    fill_sine_table(m_sine, {.amplitude = sine_value_range, .period = sine_period,
                                        .rounding = table_rounding::toward_zero});
}

std::string_view palette_fade_plasma::math_formula() const noexcept {
    if (m_version == version::stripes) {
        return "c = 0.3·(sin(10x + t) + sin(10(x·sin(t/2) + y·cos(t/3)) + t) + sin(√(100r² + 1) + t))";
    }
    return "c = sin(t1 + 0.02y) + sin(t2 + 0.03y + p4/2) + sin(p3 + p4/4) + sin(p4), p3 = t3 + 0.01x, p4 = t4 + 0.02x";
}

std::string_view palette_fade_plasma::description() const noexcept {
    switch (m_version) {
        case version::fixed_point_interpolated:
            return "plasma: four sines in fixed point, the sine table interpolated, under fading palettes.";
        case version::fixed_point:
            return "plasma: four sines in fixed point, straight from the sine table, under fading palettes.";
        case version::floats: return "plasma: four sines in floats, under fading palettes.";
        default: return "plasma: moving, turning and round stripes in floats, under fading palettes.";
    }
}

void palette_fade_plasma::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::v)) {
        m_version = cycle(m_version, version::count);
    }
}

void palette_fade_plasma::animate_timeline(std::uint32_t system_time) {
    m_timeline.update(system_time);
    fade_palettes_over_time(screen(), m_timeline, 3000, 500, m_palette_1, m_palette_2);
    fade_palettes_over_time(screen(), m_timeline, 3000 + 2500 * 1, 500, m_palette_2, m_palette_3);
    fade_palettes_over_time(screen(), m_timeline, 3000 + 2500 * 2, 500, m_palette_3, m_palette_4);
    fade_palettes_over_time(screen(), m_timeline, 3000 + 2500 * 3, 500, m_palette_4, m_palette_1);
    m_timeline.jump(3000, 3000 + 2500 * 4);
}

int palette_fade_plasma::lerp_sine(std::uint32_t angle) const noexcept {
    constexpr int bits = 16 - sine_period_bits;
    const auto position = static_cast <int>(angle & ((1u << 16) - 1));
    const int index = position >> bits;
    const int value = m_sine[static_cast <std::size_t>(index)];
    const int next_value = m_sine[static_cast <std::size_t>(index + 1)];
    return value + ((next_value - value) * (position - (index << bits)) >> bits);
}

void palette_fade_plasma::frame() {
    const std::uint32_t elapsed_time = milliseconds_since_start(time());
    animate_timeline(elapsed_time);
    m_elapsed_time = static_cast <float>(elapsed_time) * 0.001f;
    switch (m_version) {
        case version::fixed_point_interpolated: draw_fixed_point_lerp_plasma(); break;
        case version::fixed_point: draw_fixed_point_plasma(); break;
        case version::floats: draw_sine_plasma(); break;
        default: draw_complexe_plasma(); break;
    }
}

void palette_fade_plasma::draw_fixed_point(int t1, int t2, int t3, int t4) {
    auto video = screen().pixels().begin();
    for (int j = 0; j < height; ++j) {
        int p3 = t3;
        int p4 = t4;
        for (int i = 0; i < width; ++i) {
            auto c = static_cast <std::uint32_t>(sine(t1));
            c += static_cast <std::uint32_t>(sine(t2 + (p4 >> 1)));
            c += static_cast <std::uint32_t>(sine(p3 + (p4 >> 2)));
            c += static_cast <std::uint32_t>(sine(p4));
            c >>= (1 - 7 + sine_value_bits);
            *video++ = static_cast <std::uint8_t>((128 + c) & 0x0ffu);
            // an int plus a fraction, its fraction dropped towards 0
            p3 = static_cast <int>(p3 + step_1);
            p4 = static_cast <int>(p4 + step_2);
        }
        t1 = static_cast <int>(t1 + step_2);
        t2 = static_cast <int>(t2 + step_3);
    }
}

void palette_fade_plasma::draw_fixed_point_lerp_plasma() {
    const std::uint32_t fixed_time = fixed_point_time();
    constexpr int shift = sine_value_bits - sine_period_bits;
    draw_fixed_point((10 * lerp_sine(fixed_time >> 1)) >> shift, (15 * lerp_sine(fixed_time >> 2)) >> shift,
                     (5 * lerp_sine(fixed_time)) >> shift, (1 * lerp_sine(fixed_time + (fixed_time >> 1))) >> shift);
}

void palette_fade_plasma::draw_fixed_point_plasma() {
    const std::uint32_t fixed_time = fixed_point_time() >> (16 - sine_period_bits);
    constexpr int shift = sine_value_bits - sine_period_bits;
    const auto at = [](std::uint32_t angle) { return static_cast <int>(angle & (sine_period - 1)); };
    draw_fixed_point((10 * sine(at(fixed_time >> 1))) >> shift, (15 * sine(at(fixed_time >> 2))) >> shift,
                     (5 * sine(at(fixed_time))) >> shift, (1 * sine(at(fixed_time + (fixed_time >> 1)))) >> shift);
}

void palette_fade_plasma::draw_sine_plasma() {
    // C's sin of floats, in double, each result kept in a float
    const auto sine_in_double = [](float v) { return std::sin(static_cast <double>(v)); };
    const auto t = m_elapsed_time;
    auto t1 = static_cast <float>(10.f * sine_in_double(t * .5f));
    auto t2 = static_cast <float>(15.f * sine_in_double(t * .25f));
    const auto t3 = static_cast <float>(5.f * sine_in_double(t));
    const auto t4 = static_cast <float>(1.f * sine_in_double(t * 1.5f));
    auto video = screen().pixels().begin();
    for (int j = 0; j < height; ++j) {
        float p3 = t3;
        float p4 = t4;
        for (int i = 0; i < width; ++i) {
            auto c = static_cast <float>(sine_in_double(t1));
            c = static_cast <float>(c + sine_in_double(t2 + p4 * 0.5f));
            c = static_cast <float>(c + sine_in_double(p3 + p4 * 0.25f));
            c = static_cast <float>(c + sine_in_double(p4));
            c *= 0.5f;
            *video++ = static_cast <std::uint8_t>(static_cast <int>(128 + 128 * c) & 0xff);
            p3 += 0.01f;
            p4 += 0.02f;
        }
        t1 += 0.02f;
        t2 += 0.03f;
    }
}

void palette_fade_plasma::draw_complexe_plasma() {
    const auto t = static_cast <double>(m_elapsed_time);
    auto video = screen().pixels().begin();
    for (int j = 0; j < height; ++j) {
        const float y = -0.5f + 1.0f * static_cast <float>(j) / height;
        for (int i = 0; i < width; ++i) {
            const float x = -0.5f + 1.0f * static_cast <float>(i) / width;
            const auto cx = static_cast <float>(x + 0.5f * std::sin(static_cast <double>(m_elapsed_time * (1 / 5.f))));
            const auto cy = static_cast <float>(y + 0.5f * std::cos(static_cast <double>(m_elapsed_time * (1 / 8.f))));
            auto c = static_cast <float>(
                // moving vertical stripes
                std::sin(static_cast <double>(x * 10 + m_elapsed_time)) +
                // turning and zooming stripes
                std::sin(10 * (x * std::sin(static_cast <double>(m_elapsed_time * 0.5f)) +
                               y * std::cos(static_cast <double>(m_elapsed_time * 0.33f))) + t) +
                // moving round stripes
                std::sin(std::sqrt(static_cast <double>(100 * euler::length_squared(euler::vec2f(cx, cy)) + 1)) + t));
            c *= 0.3f;
            *video++ = static_cast <std::uint8_t>(static_cast <int>(128 + 128 * c) & 0xff);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_palette_fade_plasma() {
    return std::make_unique <palette_fade_plasma>();
}

} // namespace demoscene
