#pragma once

#include <neutrino/geometry_types.hh>

#include <cstdint>
#include <span>

/**
 * Pictures onto a screen of palette indices: drawn whole, keyed, or-ed or added at a place, and
 * rectangles copied from one screen to another, each clipped to the screen.
 */
namespace demoscene {

/// A picture's pixels to draw: @p width by @p height palette indices, row by row.
struct picture_view {
    int width = 0;
    int height = 0;
    std::span <const std::uint8_t> pixels;
};

/// How draw_picture() puts a picture's pixels on the screen.
enum class picture_op {
    copy,           ///< each pixel over the screen's
    keyed,          ///< each pixel but the key over the screen's
    or_keyed,       ///< each pixel but the key or-ed into the screen's
    add_saturated   ///< each pixel added to the screen's, the sum held to the ceiling
};

/// The way draw_picture() draws a picture.
struct picture_params {
    picture_op op = picture_op::copy;
    std::uint8_t key = 0;           ///< the index keyed and or_keyed leave out
    std::uint8_t ceiling = 255;     ///< the most add_saturated's sums reach
};

/**
 * @p picture drawn on @p screen, its rows @p width pixels, with the picture's top left at
 * (@p x, @p y), as @p params says. The picture's pixels off the screen's columns and rows are
 * left out, so a picture can stand partly or wholly off it.
 * @throws std::invalid_argument for rows of no pixels, a picture of a negative size, or one with
 *         fewer pixels than its size.
 */
void draw_picture(std::span <std::uint8_t> screen, int width, int x, int y, picture_view picture,
                  const picture_params& params = {});

/**
 * The rectangle @p area of @p from copied to the same place on @p to, both screens' rows @p width
 * pixels; the part of the rectangle off either screen is left out.
 * @throws std::invalid_argument for rows of no pixels.
 */
void copy_rect(std::span <std::uint8_t> to, std::span <const std::uint8_t> from, int width,
               const neutrino::rect& area);

} // namespace demoscene
