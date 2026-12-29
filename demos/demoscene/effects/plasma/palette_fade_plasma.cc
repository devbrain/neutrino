#include "plasmas.hh"
#include "../../oldskewlish_gfx.hh"
#include "../../screen/screen_effect.hh"
#include "../../x86_conversion.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief plasma by Pierre-Jean Turpeau (oldskewlish): one plasma of four sines drawn four
 *        ways, V moving to the next: in fixed point with a sine table interpolated, in fixed
 *        point with the bare table, in floats, and a float plasma of moving, turning and round
 *        stripes. Its palette fades through four, half a second each, every two and a half
 *        seconds, round and round from the third second on.
 *
 * The fixed-point versions keep the program's steps: their angles go on by fractions added to
 * ints, so those still positive do not move with the smaller steps, and the sums shift as
 * unsigned. The sample's Space is the card's here, so V moves to the next version.
 */
class palette_fade_plasma final : public screen_effect {
    static constexpr int width = oldskewlish_x86.size.width;
    static constexpr int height = oldskewlish_x86.size.height;

public:
    palette_fade_plasma();

    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    using palette = std::array <std::uint32_t, 256>;

    static constexpr int sine_period_bits = 9;
    static constexpr int sine_period = 1 << sine_period_bits;
    static constexpr int sine_pi = sine_period / 2;
    static constexpr int sine_value_bits = 12;
    static constexpr int sine_value_range = 1 << sine_value_bits;
    // the steps the fixed-point versions add to their int angles
    static constexpr double step_1 = sine_pi / std::numbers::pi * 0.01;
    static constexpr double step_2 = sine_pi / std::numbers::pi * 0.02;
    static constexpr double step_3 = sine_pi / std::numbers::pi * 0.03;

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    // the timeline: AnimateTimeline's fades and its jump back to the third second
    void animate_timeline(std::uint32_t system_time);
    void fade_palette_time(std::uint32_t start_time, std::uint32_t duration, const palette& from, const palette& to);
    void set_palette(const palette& colors);
    [[nodiscard]] int sine(int angle) const noexcept {
        return m_sine[static_cast <std::size_t>(angle & (sine_period - 1))];
    }
    // IntLUTFixedPointLerp on the sine table, for an angle with 16 bits of fraction
    [[nodiscard]] int lerp_sine(std::uint32_t angle) const noexcept;
    // FloatToFP16 of the time over 100, past an int's range after 55 minutes as x86 converts it
    [[nodiscard]] std::uint32_t fixed_point_time() const noexcept {
        return static_cast <std::uint32_t>(x86_int(m_elapsed_time / 100 * 65536));
    }
    void draw_fixed_point_lerp_plasma();
    void draw_fixed_point_plasma();
    void draw_sine_plasma();
    void draw_complexe_plasma();
    void draw_fixed_point(int t1, int t2, int t3, int t4);

    std::array <int, sine_period + 1> m_sine{};
    palette m_p1{};
    palette m_p2{};
    palette m_p3{};
    palette m_p4{};
    // the timeline's times in milliseconds, -1 for a start still to come
    std::int32_t m_start_time = -1;
    std::int32_t m_start_shift = 0;
    std::int32_t m_current_time = 0;
    float m_elapsed_time = 0;
    int m_version = 0;
};

palette_fade_plasma::palette_fade_plasma()
    : screen_effect(oldskewlish_x86, frame_start::keep) {
    const auto make = [](const auto& gradients) {
        palette colors{};
        for (const auto& [from_index, from_rgb, to_index, to_rgb] : gradients) {
            const auto part = oldskewlish_gfx::linear_gradient(from_index, from_rgb, to_index, to_rgb);
            for (std::size_t i = 0; i < part.size(); ++i) {
                colors[static_cast <std::size_t>(from_index) + i] = part[i];
            }
        }
        return colors;
    };
    struct gradient {
        int from_index;
        std::uint32_t from_rgb;
        int to_index;
        std::uint32_t to_rgb;
    };
    const auto p2 = oldskewlish_gfx::trigonometric_gradient(
        0, 255, {{{0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {1.0f, 1.0f, 0.5f}, {0.8f, 0.9f, 0.3f}}});
    for (std::size_t i = 0; i < m_p2.size(); ++i) {
        m_p2[i] = p2[i];
    }
    m_p3 = make(std::array <gradient, 3>{{
        {0, 0x40e0d0, 85, 0xff8c00}, {85, 0xff8c00, 170, 0xff0080}, {171, 0xff0080, 255, 0x40e0d0}}});
    m_p4 = make(std::array <gradient, 2>{{{0, 0xff00ff, 127, 0x02fdff}, {128, 0x02fdff, 255, 0xff00ff}}});
    m_p1 = make(std::array <gradient, 4>{{{0, 0xff007b, 80, 0xffc2f6}, {81, 0xffc2f6, 127, 0xfffa5a},
                                          {128, 0xfffa5a, 180, 0xffca00}, {181, 0xffca00, 255, 0xff007b}}});
    set_palette(m_p1);
    for (int i = 0; i < sine_period + 1; ++i) {
        m_sine[static_cast <std::size_t>(i)] =
            static_cast <int>(sine_value_range * std::sin(i * (2 * std::numbers::pi) / sine_period));
    }
}

std::string_view palette_fade_plasma::math_formula() const noexcept {
    if (m_version == 3) {
        return "c = 0.3·(sin(10x + t) + sin(10(x·sin(t/2) + y·cos(t/3)) + t) + sin(√(100r² + 1) + t))";
    }
    return "c = sin(t1 + 0.02y) + sin(t2 + 0.03y + p4/2) + sin(p3 + p4/4) + sin(p4), p3 = t3 + 0.01x, p4 = t4 + 0.02x";
}

std::string_view palette_fade_plasma::description() const noexcept {
    switch (m_version) {
        case 0: return "plasma: four sines in fixed point, the sine table interpolated, under fading palettes.";
        case 1: return "plasma: four sines in fixed point, straight from the sine table, under fading palettes.";
        case 2: return "plasma: four sines in floats, under fading palettes.";
        default: return "plasma: moving, turning and round stripes in floats, under fading palettes.";
    }
}

void palette_fade_plasma::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::v)) {
        m_version = (m_version + 1) % 4;
    }
}

void palette_fade_plasma::set_palette(const palette& colors) {
    for (std::size_t i = 0; i < colors.size(); ++i) {
        screen().set_palette_color(static_cast <int>(i), oldskewlish_gfx::to_color(colors[i]));
    }
}

void palette_fade_plasma::fade_palette_time(std::uint32_t start_time, std::uint32_t duration, const palette& from,
                                            const palette& to) {
    const auto elapsed = static_cast <std::int32_t>(static_cast <std::uint32_t>(m_current_time) - start_time);
    if (elapsed >= 0 && static_cast <std::uint32_t>(elapsed) <= duration) {
        const float factor = static_cast <float>(elapsed) / static_cast <float>(duration);
        set_palette(oldskewlish_gfx::fade_palette(from, to, factor));
    }
}

void palette_fade_plasma::animate_timeline(std::uint32_t system_time) {
    // UpdateTimelineTime
    if (m_start_time == -1) {
        m_start_time = static_cast <std::int32_t>(system_time - static_cast <std::uint32_t>(m_start_shift));
    }
    m_current_time = static_cast <std::int32_t>(system_time - static_cast <std::uint32_t>(m_start_time));
    fade_palette_time(3000, 500, m_p1, m_p2);
    fade_palette_time(3000 + 2500 * 1, 500, m_p2, m_p3);
    fade_palette_time(3000 + 2500 * 2, 500, m_p3, m_p4);
    fade_palette_time(3000 + 2500 * 3, 500, m_p4, m_p1);
    // JumpTimelineTo(3000, 13000)
    if (m_current_time >= 3000 + 2500 * 4) {
        m_start_time = -1;
        m_start_shift = 3000;
    }
}

int palette_fade_plasma::lerp_sine(std::uint32_t angle) const noexcept {
    constexpr int bits = 16 - sine_period_bits;
    const auto fp_i = static_cast <int>(angle & ((1u << 16) - 1));
    const int xa = fp_i >> bits;
    const int ya = m_sine[static_cast <std::size_t>(xa)];
    const int yb = m_sine[static_cast <std::size_t>(xa + 1)];
    return ya + ((yb - ya) * (fp_i - (xa << bits)) >> bits);
}

void palette_fade_plasma::frame() {
    const std::uint32_t elapsed_time = oldskewlish_milliseconds(time());
    animate_timeline(elapsed_time);
    m_elapsed_time = static_cast <float>(elapsed_time) * 0.001f;
    switch (m_version) {
        case 0: draw_fixed_point_lerp_plasma(); break;
        case 1: draw_fixed_point_plasma(); break;
        case 2: draw_sine_plasma(); break;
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
    const std::uint32_t tm = fixed_point_time();
    constexpr int shift = sine_value_bits - sine_period_bits;
    draw_fixed_point((10 * lerp_sine(tm >> 1)) >> shift, (15 * lerp_sine(tm >> 2)) >> shift,
                     (5 * lerp_sine(tm)) >> shift, (1 * lerp_sine(tm + (tm >> 1))) >> shift);
}

void palette_fade_plasma::draw_fixed_point_plasma() {
    const std::uint32_t tm = fixed_point_time() >> (16 - sine_period_bits);
    constexpr int shift = sine_value_bits - sine_period_bits;
    const auto at = [](std::uint32_t angle) { return static_cast <int>(angle & (sine_period - 1)); };
    draw_fixed_point((10 * sine(at(tm >> 1))) >> shift, (15 * sine(at(tm >> 2))) >> shift, (5 * sine(at(tm))) >> shift,
                     (1 * sine(at(tm + (tm >> 1)))) >> shift);
}

void palette_fade_plasma::draw_sine_plasma() {
    // C's sin of floats, in double, each result kept in a float
    const auto dsin = [](float v) { return std::sin(static_cast <double>(v)); };
    const auto t = m_elapsed_time;
    auto t1 = static_cast <float>(10.f * dsin(t * .5f));
    auto t2 = static_cast <float>(15.f * dsin(t * .25f));
    const auto t3 = static_cast <float>(5.f * dsin(t));
    const auto t4 = static_cast <float>(1.f * dsin(t * 1.5f));
    auto video = screen().pixels().begin();
    for (int j = 0; j < height; ++j) {
        float p3 = t3;
        float p4 = t4;
        for (int i = 0; i < width; ++i) {
            auto c = static_cast <float>(dsin(t1));
            c = static_cast <float>(c + dsin(t2 + p4 * 0.5f));
            c = static_cast <float>(c + dsin(p3 + p4 * 0.25f));
            c = static_cast <float>(c + dsin(p4));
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
                std::sin(std::sqrt(static_cast <double>(100 * (cx * cx + cy * cy) + 1)) + t));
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
