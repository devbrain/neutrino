#pragma once

#include <array>
#include <cstdint>
#include <span>

/**
 * The palette tools of Johan Gardhage's RETRO library (retro-demoeffects, retrocolor.h) that the
 * ported programs use: a palette of 256 colours chosen by median cut for a texture shaded 128
 * ways, and a table from a texel and a shade to the nearest of those colours.
 */
namespace demoscene::retro_color {

/// RETRO_Palette: a colour's red, green and blue, 6 bits each where the library uses them.
struct rgb {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
};

/// What RETRO_CreateOptimalPaletteAndShadeTable leaves in RETRO_OptimalPalette and
/// RETRO_ShadeTable.
struct optimal_palette {
    std::array <rgb, 256> palette{};                ///< 6 bits a component
    std::array <std::uint8_t, 4096> shadetable{};   ///< texel · 128 + shade: a palette entry
};

/**
 * RETRO_CreateOptimalPaletteAndShadeTable for the texture palette @p colors.
 *
 * Each colour, its components held to 63, is lit 128 ways by RETRO_PhongIllumination, at the
 * angles (127 - shade) / 128 of a right angle: diffuse 0.9 times the cosine, specular 0.7 times
 * the cosine of twice the angle to the power 150 below an eighth of a turn, both times the
 * light's 0.83, the sum held to 0 .. 1 and times 63, truncated. The cube of 6-bit colours is
 * then cut 8 times over, each part first shrunk to the lit colours in it, then cut across its
 * longest side at the colour that passes half of them; each of the 256 parts gives its middle.
 * The shade table gives each lit colour the nearest of those, the first of equals. The
 * library's float and double arithmetic is kept, step by step.
 *
 * @throws std::invalid_argument for more than 32 colours, past the library's table of 4096.
 */
[[nodiscard]] optimal_palette make_optimal_palette(std::span <const rgb> colors);

} // namespace demoscene::retro_color
