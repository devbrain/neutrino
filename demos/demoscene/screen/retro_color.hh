#pragma once

#include "display.hh"

#include <neutrino/video/color.hh>

#include <array>
#include <cstdint>
#include <span>

/**
 * The palette tools of Johan Gardhage's RETRO library (retro-demoeffects, retrocolor.h) that the
 * ported programs use: a palette of 256 colours chosen by median cut for a texture shaded 128
 * ways, and a table from a texel and a shade to the nearest of those colours.
 */
namespace demoscene::retro_color {

/// What RETRO_CreateOptimalPaletteAndShadeTable leaves in RETRO_OptimalPalette and
/// RETRO_ShadeTable.
struct optimal_palette {
    std::array <dac_color, 256> palette{};
    std::array <std::uint8_t, 4096> shadetable{};   ///< texel · 128 + shade: a palette entry
};

/// A picture's palette as RETRO_LoadImage reads it, its bytes unscaled: @p colors as DAC
/// entries, each component the 6-bit value its file stores. RETRO took a PCX's last 768 bytes;
/// decode_picture() gives those for a 256-colour PCX, which the library's maps are.
/// @throws std::invalid_argument for a component past 63, which is no 6-bit value.
[[nodiscard]] std::array <dac_color, 256> unscaled(const std::array <neutrino::color, 256>& colors);

/**
 * RETRO_CreateOptimalPaletteAndShadeTable for the texture palette @p colors.
 *
 * Each colour is lit 128 ways by RETRO_PhongIllumination, at the angles (127 - shade) / 128 of a
 * right angle: diffuse 0.9 times the cosine, specular 0.7 times the cosine of twice the angle to
 * the power 150 below an eighth of a turn, both times the light's 0.83, the sum held to 0 .. 1
 * and times 63, truncated. The cube of 6-bit colours is then cut 8 times over, each part first
 * shrunk to the lit colours in it, then cut across its longest side at the colour that passes
 * half of them; each of the 256 parts gives its middle. The shade table gives each lit colour
 * the nearest of those, the first of equals. The library's float and double arithmetic is kept,
 * step by step.
 *
 * @throws std::invalid_argument for more than 32 colours, past the library's table of 4096.
 */
[[nodiscard]] optimal_palette make_optimal_palette(std::span <const dac_color> colors);

} // namespace demoscene::retro_color
