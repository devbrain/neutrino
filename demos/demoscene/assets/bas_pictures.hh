#pragma once

#include <neutrino/video/color.hh>

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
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

/// The picture an Autodesk Animator CEL @p file holds: a 32-byte header (the word 0x9119, the
/// words width, height, x and y, the bytes 8 bits a pixel and 0 for no compression, the pixels'
/// size in a double word), 256 colours of 6 bits, then the pixels row by row.
/// @throws std::runtime_error for a file that is not such a CEL.
[[nodiscard]] indexed_picture decode_cel(std::span <const std::uint8_t> file);

/// The values of the typed constant @p name, an array of bytes, in the Pascal source @p source:
/// the decimal or $-hexadecimal numbers listed between the parentheses after its '=', comments
/// in braces left out.
/// @throws std::runtime_error for a source with no such constant, or whose list holds something
///         other than bytes and commas.
[[nodiscard]] std::vector <std::uint8_t> pascal_bytes(std::span <const std::uint8_t> source, std::string_view name);

/// BOTS.PCX, the 320x200 picture of robots Bas van Gaalen's GFXFX2 (public domain) loads.
/// Decoded once, at the first call.
[[nodiscard]] const indexed_picture& bots_picture();

/// GFXFX2.CEL, the collection's 101x21 logo, as 3D_STARS loads it. Decoded once, at the first
/// call.
[[nodiscard]] const indexed_picture& gfxfx2_logo();

/// GFXFX2.PCX, the collection's 320x200 picture of six tiles spelling GFX FX2, as 3D_TMAP2 and
/// 3D_TMAP3 load it. Decoded once, at the first call.
[[nodiscard]] const indexed_picture& gfxfx2_picture();

/// EXPLORER.INC, the collection's 157x41 logo of the word "Explorer", as STRETCH includes it: its
/// constants pal and pic. Read once, at the first call.
[[nodiscard]] const indexed_picture& explorer_logo();

} // namespace demoscene
