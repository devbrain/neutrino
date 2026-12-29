#pragma once

#include "../../screen/display.hh"

#include <array>
#include <cstdint>
#include <span>

namespace demoscene {

/**
 * @brief The polygon routine 3DCUBE, 3DL4A and Bas van Gaalen's THREEDEE unit carry, a routine of
 *        Marius Ellen's shortened: fills quadrilaterals on a screen of 320x200 palette indices.
 *
 * Each edge sets one end of each row it crosses: an edge going down the second, one going up or
 * across the first. Rows are clipped to the screen and ends clamped to it, and a row is filled
 * from its smaller end to its larger.
 *
 * The routine keeps the row ends on the stack, where each call finds the ones the call before
 * left; so does this one, from a table of 0s. A face with its corners all on one row sets only
 * the first end of that row, which is filled to the second end the call before left on it.
 */
class clipped_polygon {
public:
    /// Fills the quadrilateral (xs[0], ys[0]) .. (xs[3], ys[3]) in colour @p c on @p screen.
    void fill(std::span <std::uint8_t> screen, std::array <int, 4> xs, std::array <int, 4> ys, std::uint8_t c);

private:
    std::array <std::array <int, 2>, screen_height> m_ends{};
};

/**
 * @brief The polygon routine 3DCUBESH and 3DHOLESH carry: fills quadrilaterals on a screen of
 *        320x200 palette indices, nothing clipped.
 *
 * Each edge sets one end of each row it crosses, as clipped_polygon's do, and the row ends stay
 * between calls as they do there. A row is filled from one pixel left of its smaller end to its
 * larger, and not at all where either end is 0. The programs' solids stay on the screen; a
 * corner off it, where the routine would write past the screen, throws std::out_of_range.
 */
class unclipped_polygon {
public:
    /// Fills the quadrilateral (xs[0], ys[0]) .. (xs[3], ys[3]) in colour @p c on @p screen.
    void fill(std::span <std::uint8_t> screen, std::array <int, 4> xs, std::array <int, 4> ys, std::uint8_t c);

private:
    std::array <std::array <int, 2>, screen_height> m_ends{};
};

} // namespace demoscene
