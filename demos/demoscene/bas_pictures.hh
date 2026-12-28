#pragma once

#include <neutrino/video/color.hh>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace demoscene {

/// A picture of 256 colours: its palette indices row by row, and its palette's colours.
struct indexed_picture {
    int width = 0;
    int height = 0;
    std::vector <std::uint8_t> pixels;
    std::array <neutrino::color, 256> palette{};    ///< the file's, black past its end
};

/// The picture @p file holds, in a format the engine's load_image() reads (PCX, ...).
/// @throws std::runtime_error for one that does not decode, or whose pixels are not 8-bit
///         palette indices.
[[nodiscard]] indexed_picture decode_indexed_picture(std::span <const std::uint8_t> file);

/// BOTS.PCX, the 320x200 picture of robots Bas van Gaalen's GFXFX2 (public domain) loads.
/// Decoded once, at the first call.
[[nodiscard]] const indexed_picture& bots_picture();

} // namespace demoscene
