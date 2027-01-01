#pragma once

#include "../runtime/glibc_random.hh"
#include "../screen/display.hh"

#include <array>
#include <cstdint>
#include <span>

/**
 * The fire of Johan Gardhage's RETRO library (retro-demoeffects, retrogfx.h) that the ported
 * programs burn, on the library's 320x240 screen of palette indices, row by row: the fuel at
 * its bottom, the lines drawn into it, and the blur that makes it rise and cool.
 */
namespace demoscene {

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
 * its row and, wrapping, the top rows a tap under the last ones reaches. Bas's fires take their
 * means with mean4_in_place() (raster/pixel_passes.hh), four taps and a store of their own.
 *
 * @throws std::invalid_argument for no taps, or a buffer shorter than the library's screen.
 */
void mean_blur(std::span <std::uint8_t> buffer, std::span <const blur_tap> taps, int decay, blur_edges edges);

/// The fuel of RETRO's fires: for each column of @p fire, a screen of the library's width,
/// one RANDOM(@p one_in); where it is 0, the column's bottom @p rows rows are 255.
/// @throws std::invalid_argument for fewer than 0 rows, or more than @p fire holds.
void flare_bottom(std::span <std::uint8_t> fire, int rows, int one_in, glibc_random& random);

} // namespace demoscene
