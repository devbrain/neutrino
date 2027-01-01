#include "themes.hh"

#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <utility>

namespace demoscene {

namespace {
    /// A channel's value, rounded and kept within 0 to 255.
    std::uint8_t channel(float v) noexcept {
        return static_cast <std::uint8_t>(std::lround(euler::clamp(v, 0.0f, 255.0f)));
    }

    float power(const power_channel& c, float t) noexcept {
        return c.base + c.scale * euler::pow(t, c.exponent);
    }
}

void set_palette_gradient(neutrino::indexed_canvas& canvas, palette_theme stops) {
    neutrino::palette_builder builder(256);
    builder.ramp(stops);
    const neutrino::palette pal = std::move(builder).build();
    const int first = stops.front().index;
    const int last = stops.back().index;
    for (int i = first; i <= last; ++i) {
        canvas.set_palette_color(i, pal.get_color(static_cast <std::size_t>(i)));
    }
}

void set_palette_gradient(neutrino::indexed_canvas& canvas, std::initializer_list <neutrino::palette_stop> stops) {
    set_palette_gradient(canvas, palette_theme(stops.begin(), stops.size()));
}

void set_palette_banks(neutrino::indexed_canvas& canvas, const std::array <power_ramp, 3>& ramps) {
    set_palette_curve(canvas, 0, 63, ramps[0]);
    set_palette_curve(canvas, 64, 127, ramps[1]);
    set_palette_curve(canvas, 128, 191, ramps[2]);
    set_palette_gradient(canvas, {{192, {0, 0, 0}}, {255, {255, 255, 255}}});
}

neutrino::color power_ramp::operator()(float t) const noexcept {
    return {channel(power(r, t)), channel(power(g, t)), channel(power(b, t))};
}

neutrino::color sine_rainbow::operator()(float t) const noexcept {
    constexpr float third = euler::constants <float>::two_pi / 3.0f;
    const float a = euler::constants <float>::two_pi * turns * t;
    return {channel(middle + amplitude * euler::sin(a)), channel(middle + amplitude * euler::sin(a + third)),
            channel(middle + amplitude * euler::sin(a + 2.0f * third))};
}

neutrino::color hue_wheel(float t) noexcept {
    const float h = t * 6.0f;
    const float whole = euler::floor(h);
    const std::uint8_t q = channel((h - whole) * 255.0f);
    const auto p = static_cast <std::uint8_t>(255 - q);
    switch ((static_cast <int>(whole) % 6 + 6) % 6) {
        case 0: return {255, q, 0};
        case 1: return {p, 255, 0};
        case 2: return {0, 255, q};
        case 3: return {0, p, 255};
        case 4: return {q, 0, 255};
        default: return {255, 0, p};
    }
}

} // namespace demoscene
