#pragma once

#include "../runtime/glibc_random.hh"

#include <cstdint>
#include <span>

/**
 * The drawing of Johan Gardhage's RETRO library (retro-demoeffects, retrogfx.h) that the ported
 * programs use, on the library's framebuffer: 320x240 palette indices, row by row.
 */
namespace demoscene::retro_gfx {

inline constexpr int width = 320;
inline constexpr int height = 240;

/// RETRO_PutPixel: @p color at y · 320 + x, so an x off a row's end lands on the row next to it.
/// Nothing is drawn where y is no row of the 240 or the pixel is outside the buffer, where the
/// library would read or write outside its arrays.
void put_pixel(std::span <std::uint8_t> buffer, int x, int y, std::uint8_t color) noexcept;

/// RETRO_DrawLine: a line from (x1, y1) to (x2, y2), both ends drawn, each of its pixels on the
/// screen in @p color. It steps along its longer axis, the other stepping where an error term,
/// grown by the shorter's length plus 1 each step, reaches the longer's length plus 1. The
/// screen is @p buffer_width pixels a row and @p buffer_height rows, the library's by default.
/// The steps off the screen along the longer axis are not taken, and the arithmetic is in 64
/// bits, where the library's ints overflow for ends 2^30 apart.
/// @throws std::invalid_argument for a buffer shorter than such a screen.
void draw_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color,
               int buffer_width = width, int buffer_height = height);

/// RETRO_DrawFireLine: draw_line's steps from (x1, y1) to (x2, y2), each of its pixels on
/// the screen @p color plus RANDOM(@p intensity); one random number a pixel drawn.
/// @throws std::invalid_argument for a buffer shorter than the library's screen.
void draw_fire_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color,
                    std::uint8_t intensity, glibc_random& random);

/// Where a blur reads the pixels off the screen.
enum class blur_edges {
    clamp,                                  ///< RETRO_BLUR_CLAMP: the nearest edge's pixel
    /// RETRO_BLUR_WRAP: the library's unsigned remainder, (unsigned) x % 320 and
    /// (unsigned) y % 240, so the column left of the first is 255 and the row under the last 0
    wrap
};

/**
 * RETRO_Blur with RETRO_BLUR_4 and the edges clamped: each pixel, in place and row by row,
 * becomes the mean of 4: the one above it, the 2 beside it and the one under it, less @p decay
 * where the mean is above it. Pixels off the screen are its nearest edge's.
 *
 * @throws std::invalid_argument for a buffer shorter than the library's screen.
 */
void blur_4(std::span <std::uint8_t> buffer, int decay);

/**
 * RETRO_Blur with RETRO_BLUR_8: each pixel, in place and row by row, becomes the mean of 8: the
 * 2 beside it on its row and the 3 under it on each of the next 2 rows, less @p decay where the
 * mean is above it, so the colours rise and a mean of 1 to @p decay stays. Pixels off the
 * screen are read as @p edges says.
 *
 * @throws std::invalid_argument for a buffer shorter than the library's screen.
 */
void blur_8(std::span <std::uint8_t> buffer, int decay, blur_edges edges = blur_edges::clamp);

} // namespace demoscene::retro_gfx
