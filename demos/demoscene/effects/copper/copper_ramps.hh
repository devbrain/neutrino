#pragma once

#include "../../screen/display.hh"

#include <array>

/**
 * Bas van Gaalen's copper bars: their 28-colour ramps, 6-bit DAC values, COPPER's cyan,
 * COPPER2's red and COPPER3's yellow, and the bars they grow. COPPER4 draws its bars in the
 * yellow and its title in the red.
 */
namespace demoscene {

/// The colour of line @p line of Bas van Gaalen's growing copper bars, an index into a ramp:
/// the bars are 1, 2, 3, ... lines high, each from the ramp's first colour, so line l is l less
/// the largest 1 + 2 + ... + n not above it.
[[nodiscard]] constexpr int growing_band_colour(int line) noexcept {
    int bar = 1;
    while (line >= bar) {
        line -= bar;
        ++bar;
    }
    return line;
}

/// COPPER's cyan.
inline constexpr std::array <dac_color, 28> copper_cyan_ramp{{
    {2, 4, 4}, {4, 8, 8}, {6, 12, 12}, {8, 16, 16}, {10, 20, 20}, {12, 24, 24}, {14, 28, 28},
    {16, 32, 32}, {18, 36, 36}, {20, 40, 40}, {22, 44, 44}, {24, 48, 48}, {26, 52, 52},
    {26, 52, 52}, {28, 56, 56}, {28, 56, 56}, {30, 60, 60}, {30, 60, 60}, {30, 60, 60},
    {33, 63, 63}, {33, 63, 63}, {33, 63, 63}, {33, 63, 63}, {33, 63, 63}, {30, 60, 60},
    {28, 56, 56}, {26, 52, 52}, {24, 48, 48}}};
/// COPPER2's red.
inline constexpr std::array <dac_color, 28> copper_red_ramp{{
    {4, 2, 2}, {8, 4, 4}, {12, 6, 6}, {16, 8, 8}, {20, 10, 10}, {24, 12, 12}, {28, 14, 14},
    {32, 16, 16}, {36, 18, 18}, {40, 20, 20}, {44, 22, 22}, {48, 24, 24}, {52, 26, 26},
    {52, 26, 26}, {56, 28, 28}, {56, 28, 28}, {60, 30, 30}, {60, 30, 30}, {60, 30, 30},
    {63, 33, 33}, {63, 33, 33}, {63, 33, 33}, {63, 33, 33}, {63, 33, 33}, {60, 30, 30},
    {56, 28, 28}, {52, 26, 26}, {48, 24, 24}}};
/// COPPER3's yellow.
inline constexpr std::array <dac_color, 28> copper_yellow_ramp{{
    {4, 4, 2}, {8, 8, 4}, {12, 12, 6}, {16, 16, 8}, {20, 20, 10}, {24, 24, 12}, {28, 28, 14},
    {32, 32, 16}, {36, 36, 18}, {40, 40, 20}, {44, 44, 22}, {48, 48, 24}, {52, 52, 26},
    {52, 52, 26}, {56, 56, 28}, {56, 56, 28}, {60, 60, 30}, {60, 60, 30}, {60, 60, 30},
    {63, 63, 33}, {63, 63, 33}, {63, 63, 33}, {63, 63, 33}, {63, 63, 33}, {60, 60, 30},
    {56, 56, 28}, {52, 52, 26}, {48, 48, 24}}};

} // namespace demoscene
