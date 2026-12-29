#pragma once

#include <array>
#include <cstdint>

/**
 * What Bas van Gaalen's table plasmas (PLASMA, PLASMA1, PLASMA2) share: their sine tables.
 *
 * Each program unchains the VGA and leaves its map mask on all four planes, so a byte written
 * lights four pixels side by side: a row is 80 cells (the unchained_80x400 display). It sets the
 * CRTC's maximum scan line, so a row of cells is that many scanlines of the 400 the screen scans,
 * plus one, and writes its cells a retrace, 70 a second.
 */
namespace demoscene::table_plasma {

/// stab1[x] = round(sin(2 pi x / 255) * 128) + 128, as a byte: 256 at the top wraps to 0.
extern const std::array <std::uint8_t, 256> stab1;
/// stab2[x] = round(cos(2 pi x / 255) * 128) + 128, as a byte.
extern const std::array <std::uint8_t, 256> stab2;

} // namespace demoscene::table_plasma
