#include "retro_gfx.hh"
#include "lines.hh"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>

namespace demoscene::retro_gfx {

namespace {

/// @throws std::invalid_argument, naming @p what, when @p buffer holds fewer than
/// @p buffer_height rows of @p buffer_width pixels
void check_buffer(std::span <const std::uint8_t> buffer, int buffer_width, int buffer_height, const char* what) {
    const auto columns = static_cast <std::size_t>(std::max(buffer_width, 1));
    if (buffer_width < 0 || buffer_height < 0 || buffer.size() / columns < static_cast <std::size_t>(buffer_height)) {
        throw std::invalid_argument(std::string(what) + ": a buffer shorter than its screen");
    }
}

[[nodiscard]] bool on_screen(int x, int y) {
    return x >= 0 && x < width && y >= 0 && y < height;
}

} // namespace

void draw_point_wrapped(std::span <std::uint8_t> buffer, int x, int y, std::uint8_t color) noexcept {
    if (y < 0 || y >= height) {
        return;
    }
    const long long at = static_cast <long long>(y) * width + x;
    if (at >= 0 && static_cast <unsigned long long>(at) < buffer.size()) {
        buffer[static_cast <std::size_t>(at)] = color;
    }
}

void draw_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color,
               int buffer_width, int buffer_height) {
    check_buffer(buffer, buffer_width, buffer_height, "draw_line");
    for (const auto p : walk_line_pixels({x1, y1}, {x2, y2}, buffer_width, buffer_height)) {
        if (p.x() >= 0 && p.x() < buffer_width && p.y() >= 0 && p.y() < buffer_height) {
            buffer[static_cast <std::size_t>(p.y() * buffer_width + p.x())] = color;
        }
    }
}

void draw_fire_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color,
                    std::uint8_t intensity, glibc_random& random) {
    check_buffer(buffer, width, height, "draw_fire_line");
    for (const auto p : walk_line_pixels({x1, y1}, {x2, y2}, width, height)) {
        if (on_screen(p.x(), p.y())) {
            const int pixel = color + retro_below(random, intensity);
            buffer[static_cast <std::size_t>(p.y() * width + p.x())] = static_cast <std::uint8_t>(pixel);
        }
    }
}

void mean_blur(std::span <std::uint8_t> buffer, std::span <const blur_tap> taps, int decay, blur_edges edges) {
    if (taps.empty()) {
        throw std::invalid_argument("mean_blur: no pixel to take the mean of");
    }
    check_buffer(buffer, width, height, "mean_blur");
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int color = 0;
            for (const auto& [ox, oy] : taps) {
                const int sx = edges == blur_edges::wrap
                                   ? static_cast <int>(static_cast <unsigned>(x + ox) % unsigned{width})
                                   : std::clamp(x + ox, 0, width - 1);
                const int sy = edges == blur_edges::wrap
                                   ? static_cast <int>(static_cast <unsigned>(y + oy) % unsigned{height})
                                   : std::clamp(y + oy, 0, height - 1);
                color += buffer[static_cast <std::size_t>(sy * width + sx)];
            }
            color /= static_cast <int>(taps.size());
            if (color > decay) {
                color -= decay;
            }
            buffer[static_cast <std::size_t>(y * width + x)] = static_cast <std::uint8_t>(color);
        }
    }
}

void flare_bottom(std::span <std::uint8_t> fire, int rows, int chaos, glibc_random& random) {
    const auto fire_rows = static_cast <int>(fire.size() / static_cast <std::size_t>(width));
    if (rows < 0 || rows > fire_rows) {
        throw std::invalid_argument("flare_bottom: rows outside the fire");
    }
    for (int x = 0; x < width; ++x) {
        if (retro_below(random, chaos) == 0) {
            for (int y = fire_rows - rows; y < fire_rows; ++y) {
                fire[static_cast <std::size_t>(y * width + x)] = 255;
            }
        }
    }
}

} // namespace demoscene::retro_gfx
