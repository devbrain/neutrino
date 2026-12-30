#pragma once

#include "../pictures/picture.hh"
#include "../screen/display.hh"

#include <cstdint>
#include <span>

/**
 * The drawing of Pierre-Jean Turpeau's oldskewlish framework (x86/draw.h and image.h) that the
 * ported samples use, on its backbuffer: 320x200 palette indices, row by row.
 */
namespace demoscene::oldskewlish_gfx {

inline constexpr int width = oldskewlish_x86.size.width;
inline constexpr int height = oldskewlish_x86.size.height;

/// DrawCircle: a disc of @p radius about (xc, yc) in @p color, its rows clipped to the screen,
/// by Bresenham's steps. Its middle row is drawn only on rows 1 to 199, as the framework draws it.
void draw_circle(std::span <std::uint8_t> buffer, int xc, int yc, int radius, std::uint8_t color);

/// AddCircle: draw_circle's rows with @p color added to each pixel, each sum held to
/// @p clamp_color.
void add_circle(std::span <std::uint8_t> buffer, int xc, int yc, int radius, std::uint8_t color,
                std::uint8_t clamp_color);

/// DrawCircleOutline: the pixels of a circle of @p radius about (xc, yc) in @p color, those on
/// the screen, by Bresenham's steps.
void draw_circle_outline(std::span <std::uint8_t> buffer, int xc, int yc, int radius, std::uint8_t color);

/**
 * GenerateQuadraticSprite: a @p w by @p h sprite, its palette left black, @p color_range at its
 * middle falling as the distance r from it to 0 at the nearer edge: color_range·(1 - r / min(w,
 * h)·2), held to 0 to @p color_range. Within @p spot_radius it is @p color_range; over the
 * @p smoothing_size after it, the fall starts from the framework's lerp.
 */
[[nodiscard]] picture quadratic_sprite(int w, int h, std::uint8_t color_range, int spot_radius, int smoothing_size);

} // namespace demoscene::oldskewlish_gfx
