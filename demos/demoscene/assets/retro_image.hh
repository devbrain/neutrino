#pragma once

#include "../screen/retro_color.hh"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace demoscene {

/// RETRO_Image: a picture of palette indices, row by row, and its palette as its file holds it.
struct retro_image {
    int width = 0;
    int height = 0;
    std::vector <std::uint8_t> data;
    std::array <retro_color::rgb, 256> palette{};
};

/**
 * RETRO_LoadImage: the PCX picture @p file holds, read as Johan Gardhage's RETRO library reads
 * one: the size from the header's window, the pixels run-length decoded straight after the
 * 128-byte header, width times height of them, a row's padding not skipped, and the palette the
 * file's last 768 bytes, unscaled, so a file of 6-bit colours gives 6-bit colours.
 *
 * @throws std::runtime_error for a file that does not start as a PCX, a window of no pixels, a
 *         run past the picture's end, pixels cut short, or a file shorter than its palette.
 */
[[nodiscard]] retro_image load_retro_image(std::span <const std::uint8_t> file);

} // namespace demoscene
