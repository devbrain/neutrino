#pragma once

#include "../../screen/display.hh"
#include "../../screen/screen.hh"

#include <neutrino/geometry_types.hh>

#include <array>
#include <cstdint>

/**
 * The sine tables of Bas van Gaalen's table plasmas (PLASMA1, PLASMA, PLASMA2, PLASMA3 and
 * PLASMAT), and the palette of three sines under PLASMAT and GFXFX2's PLASMA2.
 *
 * PLASMA1, PLASMA and PLASMA2 draw big cells for the price of one byte each: they unchain the
 * VGA and leave its map mask on all four planes, so a byte written lights four pixels side by
 * side and a row is 80 cells (the unchained_80x400 display); and they set the CRTC's maximum scan
 * line, so a row of cells is that many scanlines of the 400 the screen scans, plus one. They
 * write their cells a retrace, 70 a second.
 */
namespace demoscene::table_plasma {

/// sine_table[x] = round(sin(2 pi x / 255) * 128) + 128, as a byte: 256 at the top wraps to 0.
extern const std::array <std::uint8_t, 256> sine_table;
/// cosine_table[x] = round(cos(2 pi x / 255) * 128) + 128, as a byte.
extern const std::array <std::uint8_t, 256> cosine_table;

/// Entry i is 32 + Trunc(31·Sin(iπ/128)), 32 + Trunc(31·Sin(2iπ/128)) and
/// 32 + Trunc(31·Cos(k·iπ/128)), k = @p blue_turns, in Turbo Pascal's software Reals, whose
/// sines and cosines of the quarter turns fall short of 1, so each channel peaks at 62 and
/// bottoms at 2, where doubles give 63 and 1. PLASMAT's blue turns 3 times, GFXFX2's PLASMA2's 4.
[[nodiscard]] dac_palette three_sine_palette(int blue_turns);

/// PLASMA1's and PLASMA's cells: cell (x, y) of @p cells on @p s takes
/// c = (S1[x + S1[y + i]] + S2[y + S1[j]]) mod 255, S1 the sine table and S2 the cosine table,
/// each index taken mod 255 and the sum a byte, i = @p x_phase and j = @p y_phase.
void draw_table_plasma(screen& s, const neutrino::rect& cells, std::uint8_t x_phase, std::uint8_t y_phase);

} // namespace demoscene::table_plasma
