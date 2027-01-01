#include "palette.hh"

#include <neutrino/video/image/palette_builder.hh>

#include <euler/coordinates/point3.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/vector/vector.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace demoscene {

std::vector <neutrino::color> truncated_gradient(int count, dac_color from, dac_color to) {
    if (count < 0) {
        throw std::invalid_argument("truncated_gradient: a count of " + std::to_string(count));
    }
    const euler::point3f first(from.r, from.g, from.b);
    const euler::point3f last(to.r, to.g, to.b);
    const auto part = [](float value) { return static_cast <std::uint8_t>(value * 4); };
    std::vector <neutrino::color> colors;
    colors.reserve(static_cast <std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        const euler::point3f c = euler::lerp(first, last, static_cast <float>(i) / static_cast <float>(count));
        colors.emplace_back(part(c.x), part(c.y), part(c.z));
    }
    return colors;
}

neutrino::palette grey_palette() {
    neutrino::palette_builder greys(256);
    greys.ramp(0, 255, neutrino::color(0, 0, 0), neutrino::color(255, 255, 255));
    return std::move(greys).build();
}

int lerp_truncated(int from, int to, float ratio) noexcept {
    return static_cast <int>(static_cast <float>(from) + static_cast <float>(to - from) * ratio);
}

namespace {

/// Where entry @p i lies between @p from_index and @p to_index, 0 to 1; 0 for one entry.
float gradient_position(int i, int from_index, int to_index) {
    if (from_index == to_index) {
        return 0;
    }
    return static_cast <float>(i - from_index) / static_cast <float>(to_index - from_index);
}

/// The low byte of @p value without its fraction, as a float's conversion to a byte gives it on
/// x86: by way of an int.
std::uint8_t wrapped_byte(double value) {
    return static_cast <std::uint8_t>(static_cast <int>(value));
}

} // namespace

std::vector <neutrino::color> lit_gradient(int from_index, int to_index, const euler::vec3f& ambient,
                                           const euler::vec3f& diffuse, const euler::vec3f& specular,
                                           float shininess) {
    std::vector <neutrino::color> colors;
    for (int i = from_index; i <= to_index; ++i) {
        const float t = gradient_position(i, from_index, to_index);
        const auto d = static_cast <float>(std::sin(static_cast <double>(t) * euler::constants <double>::half_pi));
        const auto s = static_cast <float>(std::pow(static_cast <double>(d), static_cast <double>(shininess)));
        const euler::vec3f c = diffuse * d + specular * s + ambient;
        const auto component = [](float value) { return wrapped_byte(std::min(value, 1.f) * 255.f); };
        colors.emplace_back(component(c.r()), component(c.g()), component(c.b()));
    }
    return colors;
}

std::vector <neutrino::color> cosine_gradient(int from_index, int to_index,
                                              const std::array <euler::vec3f, 4>& params) {
    const auto& [bias, scale, oscillations, phase] = params;
    std::vector <neutrino::color> colors;
    for (int i = from_index; i <= to_index; ++i) {
        const float t = gradient_position(i, from_index, to_index);
        const auto component = [&](float b, float s, float o, float p) {
            const double c = std::cos(euler::constants <double>::two_pi * static_cast <double>(o * t + p));
            return wrapped_byte(255 * (static_cast <double>(b) + static_cast <double>(s) * c));
        };
        colors.emplace_back(component(bias.r(), scale.r(), oscillations.r(), phase.r()),
                            component(bias.g(), scale.g(), oscillations.g(), phase.g()),
                            component(bias.b(), scale.b(), oscillations.b(), phase.b()));
    }
    return colors;
}

namespace {

// IntLerp of each component, its s32 kept to a pix32_t's 8 bits: a point's lerp is IntLerp's
// from + (to - from)·ratio in floats, and the components are bytes, so the result stays in a byte
neutrino::color lerped_color(const neutrino::color& from, const neutrino::color& to, float ratio) {
    const euler::point3f c = euler::lerp(euler::point3f(from.r, from.g, from.b), euler::point3f(to.r, to.g, to.b),
                                         ratio);
    const auto component = [](float value) {
        return static_cast <std::uint8_t>(static_cast <int>(value) & 0xff);
    };
    return {component(c.x), component(c.y), component(c.z)};
}

} // namespace

std::vector <neutrino::color> linear_gradient(int from_index, std::uint32_t from_rgb, int to_index,
                                              std::uint32_t to_rgb) {
    if (to_index < from_index) {
        std::swap(from_index, to_index);
        std::swap(from_rgb, to_rgb);
    }
    std::vector <neutrino::color> colors;
    if (from_index >= 256 || to_index >= 256 || from_index < 0 || to_index < 0 || from_index == to_index) {
        return colors;
    }
    const float d = 1.f / static_cast <float>(to_index - from_index);
    for (int i = from_index; i <= to_index; ++i) {
        colors.push_back(lerped_color(hex_color(from_rgb), hex_color(to_rgb), static_cast <float>(i - from_index) * d));
    }
    return colors;
}

palette_colors fade_palettes(const palette_colors& from, const palette_colors& to, float factor) {
    palette_colors colors{};
    for (std::size_t i = 0; i < colors.size(); ++i) {
        colors[i] = lerped_color(from[i], to[i], factor);
    }
    return colors;
}

void fade_palettes_over_time(screen& s, const millisecond_timeline& time, std::uint32_t start, std::uint32_t duration,
                             const palette_colors& from, const palette_colors& to) {
    if (const auto factor = time.progress(start, duration)) {
        s.set_palette(0, fade_palettes(from, to, *factor));
    }
}

} // namespace demoscene
