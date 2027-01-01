#pragma once

#include <array>
#include <cstdint>

/**
 * The sine tables of Bas van Gaalen's table plasmas (PLASMA1, PLASMA, PLASMA2 and PLASMAT).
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

} // namespace demoscene::table_plasma
