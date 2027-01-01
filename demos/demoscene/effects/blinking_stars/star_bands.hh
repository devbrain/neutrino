#pragma once

#include "../../screen/display.hh"

#include <array>
#include <cstddef>
#include <cstdint>

/**
 * The stars of Bas van Gaalen's STARS and STARS2: a star is a cross drawn in palette entries, and
 * stepping its phase through a band of the palette brightens and fades it.
 */
namespace demoscene::star_bands {

/// The star's two 5x5 crosses, row after row: how many phases each pixel runs ahead, the middle
/// most up to phase 10 (the first), the arms' ends after it (the second), so they go black first.
inline constexpr std::array <std::array <std::uint8_t, 25>, 2> crosses{{
    {
        0, 0, 1, 0, 0,
        0, 0, 3, 0, 0,
        1, 3, 6, 3, 1,
        0, 0, 3, 0, 0,
        0, 0, 1, 0, 0
    },
    {
        0, 0, 6, 0, 0,
        0, 0, 3, 0, 0,
        6, 3, 1, 3, 6,
        0, 0, 3, 0, 0,
        0, 0, 6, 0, 0
    }
}};

/// The palette's step a phase.
inline constexpr int level_step = 6;

/// Six bands of 30 entries from entry 1, red, green, blue, yellow, cyan and white: a band's first
/// 10 entries rise in steps of 6 to 60, the next 10 fall back, the last 10 are black. Entry 0 is
/// black.
inline constexpr std::array <dac_color, 181> band_palette = [] {
    std::array <dac_color, 181> entries{};
    for (int i = 1; i <= 10; ++i) {
        const int level = level_step * i;
        const std::array <dac_color, 6> bands{
            dac_color(level, 0, 0), dac_color(0, level, 0), dac_color(0, 0, level),
            dac_color(level, level, 0), dac_color(0, level, level), dac_color(level, level, level)};
        for (std::size_t band = 0; band < bands.size(); ++band) {
            const auto first = static_cast <int>(30 * band);
            entries[static_cast <std::size_t>(first + i)] = bands[band];
            entries[static_cast <std::size_t>(first + 21 - i)] = bands[band];
        }
    }
    return entries;
}();

} // namespace demoscene::star_bands
