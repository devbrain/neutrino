#pragma once

#include <array>
#include <cstdint>
#include <span>

/**
 * Bas van Gaalen's u_3d unit (1994-1995) and the polygon of his u_vga unit: the integer 3D his
 * mode 13h programs share, read from the units the programs link. Coordinates are Pascal
 * integers and every division truncates, as Pascal's div does; the products of the programs'
 * coordinates and the tables stay far inside Pascal's 16 bits, so they are ints here.
 */
namespace demoscene::bas_3d {

inline constexpr int divd = 128;            ///< the tables' 1
inline constexpr int dist = 200;            ///< the eye's distance from the screen's plane

/// The unit's cosine over 256 steps of a turn, negated: round(-cos(i·π/128)·divd).
[[nodiscard]] const std::array <int, 256>& ctab();
/// The unit's sine over 256 steps of a turn, negated: round(-sin(i·π/128)·divd).
[[nodiscard]] const std::array <int, 256>& stab();

/// Turns (x, y, z) by dy about the y axis, then by dz about z, then by dx about x, in 256ths of
/// a turn. The tables' signs cancel in pairs: angle 0 leaves the point where it is.
void rotate(int& x, int& y, int& z, std::uint8_t dx, std::uint8_t dy, std::uint8_t dz);

/// Projects (ox, oy, oz) through the eye: x = ox·dist / (oz - dist), and y likewise, so a point
/// with a larger z is nearer and the screen's axes come out mirrored; (-1, -1) where oz is dist.
void conv3dto2d(int& x, int& y, int ox, int oy, int oz);

/// Sorts @p polyz ascending, moving @p pind's entries with it: the unit's quicksort, its pivot
/// the middle entry, so equal depths come out in the order the programs draw them.
void quicksort(std::span <int> polyz, std::span <int> pind);

/**
 * u_vga's polygon: fills the quadrilateral (x1, y1) .. (x4, y4), each corner moved by (xo, yo),
 * in colour @p c on @p dst, rows of 320 pixels.
 *
 * Each edge sets one of the two ends of the rows it crosses, by its direction: an edge going
 * down the second, one going up or across the first. Rows are clipped to 1..199 and ends to
 * 1..319, and a row is filled from one pixel left of its smaller end to its larger, so column 0
 * can be drawn and row 0 cannot. A row with an end no edge sets is not filled; in the unit that
 * end is what its stack held, and 3D_FCUBE's faces set both ends of every row they cross.
 */
void polygon(std::span <std::uint8_t> dst, int x1, int y1, int x2, int y2, int x3, int y3, int x4, int y4,
             int xo, int yo, std::uint8_t c);

} // namespace demoscene::bas_3d
