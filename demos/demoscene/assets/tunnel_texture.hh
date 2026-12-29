#pragma once

#include <neutrino/video/color.hh>

#include <array>
#include <cstdint>
#include <vector>

/**
 * The gallery's procedural tunnel textures and their palettes, shared by the tunnels that map
 * one: 256x256 palette indices, row by row, and 256 colours.
 */
namespace demoscene::tunnel_texture {

inline constexpr int size = 256;

/// Texture @p pattern: 0 a stone checkerboard, 1 a hexagon grid, 2 organic ribs; another is 0s.
[[nodiscard]] std::vector <std::uint8_t> make(int pattern);

/// Palette @p theme: entry 0 near black, then 1 to 255 from dark to white through amber (0),
/// azure (1) or neon green (2); another leaves them black.
[[nodiscard]] std::array <neutrino::color, 256> palette(int theme);

} // namespace demoscene::tunnel_texture
