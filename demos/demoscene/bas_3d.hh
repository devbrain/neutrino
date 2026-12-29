#pragma once

#include <cstdint>
#include <span>

/**
 * The polygon and line of Bas van Gaalen's u_vga unit (1994-1995), which his mode 13h 3D programs
 * draw with, read from the unit the programs link. Its coordinates are Pascal integers and every
 * division truncates, as Pascal's div does.
 */
namespace demoscene::bas_3d {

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
