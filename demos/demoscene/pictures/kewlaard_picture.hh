#pragma once

#include "picture.hh"

namespace demoscene {

/// KEWLAARD.SPR with KEWLAARD.PAL, the 320x200 picture of AARDVARK's mascot that Stefan
/// Ohrhallinger's TEXTURE turns and zooms: the sprite's last column and row as words, then its
/// pixels row by row, and the palette's 256 colours in the DAC's 6 bits, widened as from_vga6()
/// widens them. Decoded once, at the first call.
/// @throws std::runtime_error for files that do not hold that.
[[nodiscard]] const picture& kewlaard_picture();

} // namespace demoscene
