#include "oldskewlish_gfx.hh"
#include "raster/circles.hh"

#include <euler/coordinates/point3.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/vector/vector.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace demoscene::oldskewlish_gfx {

namespace {

std::uint8_t& at(std::span <std::uint8_t> buffer, int x, int y) {
    return buffer[static_cast <std::size_t>(y * width + x)];
}

// DrawCircle's and AddCircle's rows, row(x0, y, len) each, clipped: first the middle one, which
// the framework draws in place of the rows from the first step to the second; then from each
// step from the second on to the next, the two rows at the earlier's x, and two at the later's
// y where y fell to other than the earlier's x
void disc(int xc, int yc, int radius, auto&& row) {
    const int xl = std::max(xc - radius, 0);
    const int xr = std::min(xc + radius, width - 1);
    const int len = xr - xl + 1;
    if (len > 0 && yc > 0 && yc < height) {
        row(xl, yc, len);
    }
    std::size_t index = 0;
    circle_step previous{};
    for (const circle_step next : oldskewlish_circle_steps(radius)) {
        if (index++ >= 2) {
            fill_mirrored_rows(xc, yc, previous.y, previous.x, width, height, row);
            if (next.stepped_down && next.y != previous.x) {
                fill_mirrored_rows(xc, yc, previous.x, next.y, width, height, row);
            }
        }
        previous = next;
    }
}

} // namespace

int int_lerp(int from, int to, float ratio) noexcept {
    return static_cast <int>(static_cast <float>(from) + static_cast <float>(to - from) * ratio);
}

void draw_circle(std::span <std::uint8_t> buffer, int xc, int yc, int radius, std::uint8_t color) {
    disc(xc, yc, radius, [&](int x, int y, int len) {
        std::fill_n(&at(buffer, x, y), len, color);
    });
}

void add_circle(std::span <std::uint8_t> buffer, int xc, int yc, int radius, std::uint8_t color,
                std::uint8_t clamp_color) {
    disc(xc, yc, radius, [&](int x, int y, int len) {
        for (int i = 0; i < len; ++i) {
            std::uint8_t& pixel = at(buffer, x + i, y);
            const int c = pixel + color;
            pixel = static_cast <std::uint8_t>(c > clamp_color ? clamp_color : c);
        }
    });
}

void draw_circle_outline(std::span <std::uint8_t> buffer, int xc, int yc, int radius, std::uint8_t color) {
    const auto plot = [&](int x, int y) {
        if (x >= 0 && y >= 0 && x < width && y < height) {
            at(buffer, x, y) = color;
        }
    };
    for (const circle_step s : oldskewlish_circle_steps(radius)) {
        plot_mirrored(xc, yc, s.x, s.y, plot);
        plot_mirrored(xc, yc, s.y, s.x, plot);
    }
}

picture quadratic_sprite(int w, int h, std::uint8_t color_range, int spot_radius, int smoothing_size) {
    picture sprite{.width = w, .height = h, .pixels = std::vector <std::uint8_t>(static_cast <std::size_t>(w * h))};
    const float a = static_cast <float>(w) * .5f;
    const float b = static_cast <float>(h) * .5f;
    const auto radius_max = static_cast <float>(std::fmin(static_cast <double>(a), static_cast <double>(b)));
    auto pixel = sprite.pixels.begin();
    for (int j = 0; j < h; ++j) {
        const float y = static_cast <float>(j) - b;
        const float yy = y * y;
        for (int i = 0; i < w; ++i) {
            const float x = static_cast <float>(i) - a;
            const float xx = x * x;
            const auto radius = static_cast <float>(std::sqrt(static_cast <double>(xx + yy)));
            int c = color_range;
            if (radius >= static_cast <float>(spot_radius + smoothing_size)) {
                c = static_cast <int>(static_cast <float>(color_range) * (1 - (radius / radius_max)));
            } else if (radius >= static_cast <float>(spot_radius)) {
                const float ratio = (radius - static_cast <float>(spot_radius)) / static_cast <float>(smoothing_size);
                const auto smoothing_radius = static_cast <float>(int_lerp(0, spot_radius + smoothing_size, ratio));
                c = static_cast <int>(static_cast <float>(color_range) * (1 - smoothing_radius / radius_max));
            }
            *pixel++ = static_cast <std::uint8_t>(std::clamp(c, 0, static_cast <int>(color_range)));
        }
    }
    return sprite;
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

std::vector <neutrino::color> lighting_gradient(int from_index, int to_index, const euler::vec3f& ambient,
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

std::vector <neutrino::color> trigonometric_gradient(int from_index, int to_index,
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
        colors.push_back(lerped_color(to_color(from_rgb), to_color(to_rgb), static_cast <float>(i - from_index) * d));
    }
    return colors;
}

palette fade_palette_lerp(const palette& from, const palette& to, float factor) {
    palette colors{};
    for (std::size_t i = 0; i < colors.size(); ++i) {
        colors[i] = lerped_color(from[i], to[i], factor);
    }
    return colors;
}

void timeline::update(std::uint32_t system_time) noexcept {
    if (m_start == -1) {
        m_start = static_cast <std::int32_t>(system_time - static_cast <std::uint32_t>(m_shift));
    }
    m_previous = m_now;
    m_now = static_cast <std::int32_t>(system_time - static_cast <std::uint32_t>(m_start));
}

bool timeline::reached(std::uint32_t at) const noexcept {
    return static_cast <std::uint32_t>(m_previous) < at && static_cast <std::uint32_t>(m_now) >= at;
}

std::optional <float> timeline::progress(std::uint32_t start, std::uint32_t duration) const {
    if (duration == 0) {
        throw std::invalid_argument("timeline: a span of 0 milliseconds");
    }
    const auto elapsed = static_cast <std::int32_t>(static_cast <std::uint32_t>(m_now) - start);
    if (elapsed < 0 || static_cast <std::uint32_t>(elapsed) > duration) {
        return std::nullopt;
    }
    return static_cast <float>(elapsed) / static_cast <float>(duration);
}

void timeline::jump(std::int32_t to, std::int32_t at) noexcept {
    if (m_now >= at) {
        m_start = -1;
        m_shift = to;
    }
}

void fade_palette_time(screen& s, const timeline& time, std::uint32_t start, std::uint32_t duration,
                       const palette& from, const palette& to) {
    if (const auto factor = time.progress(start, duration)) {
        s.set_palette(0, fade_palette_lerp(from, to, *factor));
    }
}

} // namespace demoscene::oldskewlish_gfx
