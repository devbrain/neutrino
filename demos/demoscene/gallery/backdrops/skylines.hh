#pragma once

#include <cstdint>
#include <span>

/**
 * The skylines water_reflection mirrors in its water, each a picture from the top of the sky
 * down to the horizon, in the first 64 entries of a ramp from dark to light.
 */
namespace demoscene {

enum class skyline { city_at_night, mountains_under_a_sun, block_and_spire, count };

/// A skyline's rows, from the top of the sky down to the horizon.
inline constexpr int skyline_height = 100;

/**
 * @brief @p which drawn into @p picture, screen_width by skyline_height entries, row after row.
 *
 * The city at night: a sky lightening down to the horizon, a moon of four pixels, 40 stars and
 * 16 towers, their windows of 2 by 2 pixels mostly lit, and an antenna with a beacon on each
 * tower whose middle is on the screen. The mountains under a sun: a sky, a round sun and two
 * ranges, each two sines summed, the nearer one darker. The block and spire: a sky, a block, and
 * a spire three pixels wide in its lower half. Every picture's sky covers all of it first.
 *
 * @throws std::invalid_argument when @p picture is not screen_width by skyline_height entries.
 */
void draw_skyline(skyline which, std::span <std::uint8_t> picture);

} // namespace demoscene
