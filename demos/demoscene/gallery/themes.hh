#pragma once

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette_builder.hh>

#include <euler/math/basic.hh>

#include <array>
#include <concepts>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <stdexcept>

namespace demoscene {

/// A theme's palette, a gradient through its stops: `constexpr neutrino::palette_stop ice[] = {...}`,
/// and an effect's themes a table of them.
using palette_theme = std::span <const neutrino::palette_stop>;

/// Entries from the first stop's to the last stop's, a gradient through @p stops as
/// palette_builder::ramp() runs it; the canvas's other entries are kept. The stops go in order of
/// entry, within 0 to 255, and a jump in colour is two stops on neighbouring entries.
/// @throws std::runtime_error for no stops, or a stop out of order or outside the palette; the
///         canvas is not changed then.
void set_palette_gradient(neutrino::indexed_canvas& canvas, palette_theme stops);
/// @copydoc set_palette_gradient(neutrino::indexed_canvas&, palette_theme)
void set_palette_gradient(neutrino::indexed_canvas& canvas, std::initializer_list <neutrino::palette_stop> stops);

/// Entries @p first to @p last, each the colour @p colour_at gives for its place t: 0 at
/// @p first, 1 at @p last, and 0 when they are one entry. Over 0 to 255, entry i has
/// t = i / 255, and an effect with a background sets entry 0 after the curve.
/// @throws std::invalid_argument when @p first is after @p last.
template <std::invocable <float> F>
void set_palette_curve(neutrino::indexed_canvas& canvas, int first, int last, F&& colour_at) {
    if (first > last) {
        throw std::invalid_argument("set_palette_curve: the first entry is after the last");
    }
    const auto span = static_cast <float>(last - first);
    for (int i = first; i <= last; ++i) {
        canvas.set_palette_color(i, colour_at(span > 0.0f ? static_cast <float>(i - first) / span : 0.0f));
    }
}

/// One channel of a power_ramp: base + scale · t^exponent, kept within 0 to 255.
struct power_channel {
    float scale = 0.0f;
    float exponent = 1.0f;
    float base = 0.0f;
};

/// A colour of three power channels, each rounded.
struct power_ramp {
    power_channel r;
    power_channel g;
    power_channel b;

    [[nodiscard]] neutrino::color operator()(float t) const noexcept;
};

/// A ramp whose red rises with t, green with t² and blue with t³: black through red and orange to
/// gold.
inline constexpr power_ramp red_gold_ramp{{300.0f}, {210.0f, 2.0f}, {80.0f, 3.0f}};
/// red_gold_ramp a little greener and bluer, to a paler gold.
inline constexpr power_ramp pale_gold_ramp{{300.0f}, {220.0f, 2.0f}, {100.0f, 3.0f}};

/// Four banks of 64 entries, an index's top two bits its bank and its low six its brightness:
/// 0 to 63, 64 to 127 and 128 to 191 each the curve of its ramp in @p ramps, dark to bright,
/// and 192 to 255 black to white. Entry 0, the first ramp's darkest, is the background.
void set_palette_banks(neutrino::indexed_canvas& canvas, const std::array <power_ramp, 3>& ramps);

/// @p entry of a set_palette_banks() palette at @p brightness: the same bank, its level (the
/// entry's low six bits) times @p brightness, cut toward 0 and kept within 0 to 63.
[[nodiscard]] constexpr std::uint8_t shade_in_bank(std::uint8_t entry, float brightness) noexcept {
    const auto level = static_cast <int>(static_cast <float>(entry & 0x3f) * brightness);
    return static_cast <std::uint8_t>((entry & 0xc0) + euler::clamp(level, 0, 63));
}

/// Brightness @p intensity, 0 to 1, as one of entries 1 to 255: 1 + 254·intensity cut toward 0,
/// held within them, so entry 0 stays the background.
[[nodiscard]] constexpr std::uint8_t intensity_entry(float intensity) noexcept {
    return static_cast <std::uint8_t>(euler::clamp(intensity * 254.0f + 1.0f, 1.0f, 255.0f));
}

/// A rainbow of three sines a third of a turn apart: channel k is
/// middle + amplitude · sin(2π · turns · t + k · 2π/3), rounded and kept within 0 to 255.
struct sine_rainbow {
    float turns = 1.0f;
    float middle = 127.5f;
    float amplitude = 127.5f;

    [[nodiscard]] neutrino::color operator()(float t) const noexcept;
};

/// The hue wheel at full saturation and value: red at t = 0, then yellow, green, cyan, blue and
/// magenta a sixth apart, and red again at 1.
[[nodiscard]] neutrino::color hue_wheel(float t) noexcept;

} // namespace demoscene
