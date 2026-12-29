#include "retro_gfx.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>

namespace demoscene::retro_gfx {

namespace {

/// The library's line stepping, shared by its lines: @p plot is called at each step from
/// (x1, y1) to (x2, y2), both ends included, on the screen or off it.
template <typename Plot>
void walk_line(int x1, int y1, int x2, int y2, Plot plot) {
    const int sdx = x2 - x1 < 0 ? -1 : 1;
    const int sdy = y2 - y1 < 0 ? -1 : 1;
    const int dx = sdx * (x2 - x1) + 1;
    const int dy = sdy * (y2 - y1) + 1;
    int px = x1;
    int py = y1;
    if (dx >= dy) {
        int y = 0;
        for (int x = 0; x < dx; ++x) {
            plot(px, py);
            y += dy;
            if (y >= dx) {
                y -= dx;
                py += sdy;
            }
            px += sdx;
        }
    } else {
        int x = 0;
        for (int y = 0; y < dy; ++y) {
            plot(px, py);
            x += dx;
            if (x >= dy) {
                x -= dy;
                px += sdx;
            }
            py += sdy;
        }
    }
}

[[nodiscard]] bool on_screen(int x, int y) {
    return x >= 0 && x < width && y >= 0 && y < height;
}

// RETRO_Blur: each pixel, in place and row by row, the mean of the pixels at the pattern's
// offsets from it, read off the screen as edges says, less decay where the mean is above it
template <std::size_t N>
void blur(std::span <std::uint8_t> buffer, const std::array <std::array <int, 2>, N>& pattern, int decay,
          blur_edges edges) {
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int color = 0;
            for (const auto& [ox, oy] : pattern) {
                const int sx = edges == blur_edges::wrap
                                   ? static_cast <int>(static_cast <unsigned>(x + ox) % unsigned{width})
                                   : std::clamp(x + ox, 0, width - 1);
                const int sy = edges == blur_edges::wrap
                                   ? static_cast <int>(static_cast <unsigned>(y + oy) % unsigned{height})
                                   : std::clamp(y + oy, 0, height - 1);
                color += buffer[static_cast <std::size_t>(sy * width + sx)];
            }
            color /= static_cast <int>(N);
            if (color > decay) {
                color -= decay;
            }
            buffer[static_cast <std::size_t>(y * width + x)] = static_cast <std::uint8_t>(color);
        }
    }
}

} // namespace

void draw_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color,
               int buffer_width, int buffer_height) {
    const auto columns = static_cast <std::size_t>(std::max(buffer_width, 1));
    if (buffer_width < 0 || buffer_height < 0 || buffer.size() / columns < static_cast <std::size_t>(buffer_height)) {
        throw std::invalid_argument("draw_line: a buffer shorter than its screen");
    }
    walk_line(x1, y1, x2, y2, [buffer, color, buffer_width, buffer_height](int x, int y) {
        if (x >= 0 && x < buffer_width && y >= 0 && y < buffer_height) {
            buffer[static_cast <std::size_t>(y * buffer_width + x)] = color;
        }
    });
}

void draw_fire_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color,
                    std::uint8_t intensity, retro_random& random) {
    walk_line(x1, y1, x2, y2, [buffer, color, intensity, &random](int x, int y) {
        if (on_screen(x, y)) {
            const int pixel = color + random.below(intensity);
            buffer[static_cast <std::size_t>(y * width + x)] = static_cast <std::uint8_t>(pixel);
        }
    });
}

void blur_4(std::span <std::uint8_t> buffer, int decay) {
    static constexpr std::array <std::array <int, 2>, 4> pattern{{{0, -1}, {-1, 0}, {1, 0}, {0, 1}}};
    blur(buffer, pattern, decay, blur_edges::clamp);
}

void blur_8(std::span <std::uint8_t> buffer, int decay, blur_edges edges) {
    static constexpr std::array <std::array <int, 2>, 8> pattern{{
        {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}, {-1, 2}, {0, 2}, {1, 2}}};
    blur(buffer, pattern, decay, edges);
}

} // namespace demoscene::retro_gfx
