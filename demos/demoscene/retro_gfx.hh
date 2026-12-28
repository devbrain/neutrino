#pragma once

#include "retro_random.hh"

#include <cstdint>
#include <span>

/**
 * The drawing of Johan Gardhage's RETRO library (retro-demoeffects, retrogfx.h) that the ported
 * programs use, on the library's framebuffer: 320x240 palette indices, row by row.
 */
namespace demoscene::retro_gfx {

inline constexpr int width = 320;
inline constexpr int height = 240;

/// RETRO_DrawLine: a line from (x1, y1) to (x2, y2), both ends drawn, each of its pixels on the
/// screen in @p color. It steps along its longer axis, the other stepping where an error term,
/// grown by the shorter's length plus 1 each step, reaches the longer's length plus 1.
void draw_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color);

/// RETRO_DrawFireLine: draw_line's steps from (x1, y1) to (x2, y2), each of its pixels on
/// the screen @p color plus RANDOM(@p intensity); one random number a pixel drawn.
void draw_fire_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color,
                    std::uint8_t intensity, retro_random& random);

/**
 * RETRO_Blur with RETRO_BLUR_4 and the edges clamped: each pixel, in place and row by row,
 * becomes the mean of 4: the one above it, the 2 beside it and the one under it, less @p decay
 * where the mean is above it. Pixels off the screen are its nearest edge's.
 */
void blur_4(std::span <std::uint8_t> buffer, int decay);

/**
 * RETRO_Blur with RETRO_BLUR_8 and the edges clamped: each pixel, in place and row by row,
 * becomes the mean of 8: the 2 beside it on its row and the 3 under it on each of the next 2
 * rows, less @p decay where the mean is above it, so the colours rise and a mean of 1 to
 * @p decay stays. Pixels off the screen are its nearest edge's.
 */
void blur_8(std::span <std::uint8_t> buffer, int decay);

} // namespace demoscene::retro_gfx
