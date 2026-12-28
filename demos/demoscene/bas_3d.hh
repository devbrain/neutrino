#pragma once

#include <array>
#include <cstdint>
#include <span>

/**
 * Bas van Gaalen's u_3d unit (1994-1995) and the polygon and line of his u_vga unit: the 3D his
 * mode 13h programs share, read from the units the programs link. Its coordinates are Pascal
 * integers and every division truncates, as Pascal's div does; the products of the programs'
 * coordinates and the tables stay far inside Pascal's 16 bits, so they are ints here. Only
 * rrotate works in reals.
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

/// The unit's rrotate: rotate's turns in reals, by the unit's tables of the cosine and the sine
/// over 255 steps of a turn, neither negated nor scaled, so with no division. The tables hold 256
/// entries: step 255 is a whole turn, as step 0 is. The unit's reals are Pascal's 6-byte ones;
/// in double, 3D_TMAP1's corners round to the same pixels as in them.
void rrotate(double& x, double& y, double& z, std::uint8_t dx, std::uint8_t dy, std::uint8_t dz);

/// Projects (ox, oy, oz) through the eye: x = ox·dist / (oz - dist), and y likewise, so a point
/// with a larger z is nearer and the screen's axes come out mirrored; (-1, -1) where oz is dist.
void conv3dto2d(int& x, int& y, int ox, int oy, int oz);

/// Sorts @p polyz ascending, moving @p pind's entries with it: the unit's quicksort, its pivot
/// the middle entry, so equal depths come out in the order the programs draw them. Bas's
/// programs that sort their faces themselves carry it word for word.
void quicksort(std::span <int> polyz, std::span <int> pind);

/// Whether the triangle (x1, y1), (x2, y2), (x3, y3) turns one way on the screen, the unit's
/// checkfront: (x3 - x1)·(y2 - y1) - (x2 - x1)·(y3 - y1) > 0, in Pascal's 16 bits. The programs
/// draw a face where it is false.
[[nodiscard]] bool checkfront(int x1, int y1, int x2, int y2, int x3, int y3);

/**
 * u_vga's polygon: fills the quadrilateral (x1, y1) .. (x4, y4), each corner moved by (xo, yo),
 * in colour @p c on @p dst, rows of 320 pixels.
 *
 * Each edge sets one of the two ends of the rows it crosses, by its direction: an edge going
 * down the second, one going up or across the first. Rows are clipped to 1..199 and ends to
 * 1..319, and a row is filled from one pixel left of its smaller end to its larger, so column 0
 * can be drawn and row 0 cannot. A row with an end no edge sets, which only a face with its
 * corners all on one row has, is not filled; in the unit that end is what its stack held.
 * 3D_FCUBE's and 3D_13H's frames are the same either way.
 */
void polygon(std::span <std::uint8_t> dst, int x1, int y1, int x2, int y2, int x3, int y3, int x4, int y4,
             int xo, int yo, std::uint8_t c);

/**
 * u_vga's vga_line: draws the line from (x1, y1) to (x2, y2) in colour @p c on @p dst, rows of 320
 * pixels, nothing clipped.
 *
 * The routine works in the screen's 16-bit offsets, y·320 + x: a pixel past the right edge is
 * drawn at the next row's left, and one past the screen's end is not drawn, the memory there not
 * being the screen. It takes the ends top first. A horizontal or vertical line is drawn whole;
 * another draws its first pixel, then steps along its longer axis with an error term: a steep
 * line goes one row past its lower end, its x stepping after each row's pixel, and a shallow one
 * draws its first pixel twice. A line drawn with x falling leaves the CPU's direction flag set,
 * so that the unit's cls and flip then run backwards and leave bytes 2 to 1537 of the screen as
 * they were; the programs' objects never reach those rows, and that is not done here.
 */
void vga_line(std::span <std::uint8_t> dst, int x1, int y1, int x2, int y2, std::uint8_t c);

} // namespace demoscene::bas_3d
