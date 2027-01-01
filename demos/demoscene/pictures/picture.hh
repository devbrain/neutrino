#pragma once

#include "../raster/draw_picture.hh"

#include <neutrino/video/color.hh>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace demoscene {

/// A picture of 256 colours: its palette indices row by row, and its palette's colours.
struct picture {
    int width = 0;
    int height = 0;
    std::vector <std::uint8_t> pixels;              ///< width·height indices, row by row
    /// The file's colours, black past their end: a 256-colour PCX's palette bytes or an IFF
    /// picture's CMAP bytes as stored, a CEL's 6 bits widened as from_vga6() widens them. An IFF
    /// picture whose CMAP is short of its planes' colours has greys rising to white past it.
    std::array <neutrino::color, 256> palette{};

    /// The picture's pixels, to draw; implicit, as a string's view is.
    operator picture_view() const noexcept {
        return {width, height, pixels};
    }
};

/// The colours of a 6-bit palette file, read_dac_palette() of it with each component widened as
/// from_vga6() widens it: the colours a VGA shows for it.
/// @throws std::runtime_error for other than 768 bytes, or a byte above 63.
[[nodiscard]] std::array <neutrino::color, 256> read_vga_palette(std::span <const std::uint8_t> bytes);

/// The picture @p file holds, in a format the engine's load_image() reads (PCX, CEL, IFF, ...).
/// @throws std::runtime_error for one that does not decode, or whose pixels are not 8-bit
///         palette indices.
[[nodiscard]] picture decode_picture(std::span <const std::uint8_t> file);

} // namespace demoscene
