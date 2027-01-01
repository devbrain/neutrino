#include "circles.hh"
#include "../screen/display.hh"
#include "../screen/palette.hh"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace demoscene {

namespace {

constexpr int width = mode_13h_framework.size.width;     // the framework's backbuffer
constexpr int height = mode_13h_framework.size.height;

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
    for (const circle_step next : bresenham_circle_steps(radius)) {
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

void fill_circle(std::span <std::uint8_t> buffer, int xc, int yc, int radius, std::uint8_t color) {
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
    for (const circle_step s : bresenham_circle_steps(radius)) {
        plot_mirrored(xc, yc, s.x, s.y, plot);
        plot_mirrored(xc, yc, s.y, s.x, plot);
    }
}

picture radial_sprite(int w, int h, std::uint8_t color_range, int spot_radius, int smoothing_size) {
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
                const auto smoothing_radius =
                    static_cast <float>(lerp_truncated(0, spot_radius + smoothing_size, ratio));
                c = static_cast <int>(static_cast <float>(color_range) * (1 - smoothing_radius / radius_max));
            }
            *pixel++ = static_cast <std::uint8_t>(std::clamp(c, 0, static_cast <int>(color_range)));
        }
    }
    return sprite;
}

} // namespace demoscene
