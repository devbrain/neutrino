#pragma once

#include "../runtime/glibc_random.hh"
#include "../screen/display.hh"

#include <array>
#include <cstdint>
#include <span>

/**
 * The drawing of Johan Gardhage's RETRO library (retro-demoeffects, retrogfx.h) that the ported
 * programs use, on the library's framebuffer: 320x240 palette indices, row by row.
 */
namespace demoscene::retro_gfx {

inline constexpr int width = retro_320x240.size.width;
inline constexpr int height = retro_320x240.size.height;

/// RETRO_PutPixel: @p color at y · 320 + x, so an x off a row's end lands on the row next to it.
/// Nothing is drawn where y is no row of the 240 or the pixel is outside the buffer, where the
/// library would read or write outside its arrays.
void draw_point_wrapped(std::span <std::uint8_t> buffer, int x, int y, std::uint8_t color) noexcept;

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

/// A pixel a blur reads, as an offset (x, y) from the pixel it blurs.
using blur_tap = std::array <int, 2>;

/// RETRO_BLUR_4: the pixel above, the two beside and the one under.
inline constexpr std::array <blur_tap, 4> blur_4_taps{{{0, -1}, {-1, 0}, {1, 0}, {0, 1}}};
/// RETRO_BLUR_8: the two beside on the pixel's row and the three under it on each of the next
/// two rows, the pixel itself not among them, so the colours rise.
inline constexpr std::array <blur_tap, 8> blur_8_taps{{
    {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}, {-1, 2}, {0, 2}, {1, 2}}};

/**
 * RETRO_Blur: each pixel of the library's screen, in place and row by row, becomes the mean of
 * the pixels at @p taps from it, truncated, less @p decay where the mean is above it, so a mean
 * of 1 to @p decay stays. The pixels the taps reach off the screen are read as @p edges says. A
 * tap on a pixel blurred already reads its new value: the rows above, the pixels left of it on
 * its row and, wrapping, the top rows a tap under the last ones reaches.
 *
 * @throws std::invalid_argument for no taps, or a buffer shorter than the library's screen.
 */
void mean_blur(std::span <std::uint8_t> buffer, std::span <const blur_tap> taps, int decay, blur_edges edges);

/// The fuel of RETRO's fires: for each column of @p fire, a screen of the library's width,
/// one RANDOM(@p chaos); where it is 0, the column's bottom @p rows rows are 255.
/// @throws std::invalid_argument for fewer than 0 rows, or more than @p fire holds.
void flare_bottom(std::span <std::uint8_t> fire, int rows, int chaos, glibc_random& random);

} // namespace demoscene::retro_gfx
