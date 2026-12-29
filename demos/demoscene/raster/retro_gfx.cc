#include "retro_gfx.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <cstdint>
#include <span>

namespace demoscene::retro_gfx {

namespace {

/// The steps k from 0 to @p count - 1 at which @p start + @p sign · k is on a screen of
/// @p extent: from the first such to the one after the last.
[[nodiscard]] std::pair <long long, long long> steps_on_screen(long long start, int sign, long long count,
                                                               int extent) noexcept {
    const long long first = sign > 0 ? -start : start - extent + 1;
    const long long last = sign > 0 ? extent - start : start + 1;
    return {std::max(first, 0LL), std::min(last, count)};
}

/**
 * The library's line stepping, shared by its lines: @p plot is called at each step from
 * (x1, y1) to (x2, y2), both ends included, whose coordinate along the longer axis is on a
 * screen of @p columns by @p rows. The steps off it, which draw nothing, are not taken: after k
 * steps the error term is k · the shorter length mod the longer, and the other coordinate has
 * stepped k · the shorter over the longer times, so the first step on the screen starts from
 * those. The arithmetic is in 64 bits, where the library's ints overflow for ends 2^30 apart.
 */
template <typename Plot>
void walk_line(int x1, int y1, int x2, int y2, int columns, int rows, Plot plot) {
    const long long sdx = x2 < x1 ? -1 : 1;
    const long long sdy = y2 < y1 ? -1 : 1;
    const long long dx = sdx * (static_cast <long long>(x2) - x1) + 1;
    const long long dy = sdy * (static_cast <long long>(y2) - y1) + 1;
    // The steps along the longer axis, and the other's
    const bool across = dx >= dy;
    const long long along = across ? dx : dy;
    const long long other = across ? dy : dx;
    const long long sa = across ? sdx : sdy;
    const long long so = across ? sdy : sdx;
    const long long a1 = across ? x1 : y1;
    const long long o1 = across ? y1 : x1;
    const auto [first, last] = steps_on_screen(a1, static_cast <int>(sa), along, across ? columns : rows);
    if (first >= last) {
        return;
    }
    // first and other are at most 2^31 and 2^32 + 1, so their product fits 64 unsigned bits
    const auto moved = static_cast <unsigned long long>(first) * static_cast <unsigned long long>(other);
    long long error = static_cast <long long>(moved % static_cast <unsigned long long>(along));
    long long a = a1 + sa * first;
    long long o = o1 + so * static_cast <long long>(moved / static_cast <unsigned long long>(along));
    for (long long k = first; k < last; ++k) {
        if (across) {
            plot(static_cast <int>(a), static_cast <int>(o));
        } else {
            plot(static_cast <int>(o), static_cast <int>(a));
        }
        error += other;
        if (error >= along) {
            error -= along;
            o += so;
        }
        a += sa;
    }
}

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

// RETRO_Blur: each pixel, in place and row by row, the mean of the pixels at the pattern's
// offsets from it, read off the screen as edges says, less decay where the mean is above it
template <std::size_t N>
void blur(std::span <std::uint8_t> buffer, const std::array <std::array <int, 2>, N>& pattern, int decay,
          blur_edges edges, const char* what) {
    check_buffer(buffer, width, height, what);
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

void put_pixel(std::span <std::uint8_t> buffer, int x, int y, std::uint8_t color) noexcept {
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
    walk_line(x1, y1, x2, y2, buffer_width, buffer_height, [buffer, color, buffer_width, buffer_height](int x, int y) {
        if (x >= 0 && x < buffer_width && y >= 0 && y < buffer_height) {
            buffer[static_cast <std::size_t>(y * buffer_width + x)] = color;
        }
    });
}

void draw_fire_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color,
                    std::uint8_t intensity, glibc_random& random) {
    check_buffer(buffer, width, height, "draw_fire_line");
    walk_line(x1, y1, x2, y2, width, height, [buffer, color, intensity, &random](int x, int y) {
        if (on_screen(x, y)) {
            const int pixel = color + retro_below(random, intensity);
            buffer[static_cast <std::size_t>(y * width + x)] = static_cast <std::uint8_t>(pixel);
        }
    });
}

void blur_4(std::span <std::uint8_t> buffer, int decay) {
    static constexpr std::array <std::array <int, 2>, 4> pattern{{{0, -1}, {-1, 0}, {1, 0}, {0, 1}}};
    blur(buffer, pattern, decay, blur_edges::clamp, "blur_4");
}

void blur_8(std::span <std::uint8_t> buffer, int decay, blur_edges edges) {
    static constexpr std::array <std::array <int, 2>, 8> pattern{{
        {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}, {-1, 2}, {0, 2}, {1, 2}}};
    blur(buffer, pattern, decay, edges, "blur_8");
}

} // namespace demoscene::retro_gfx
