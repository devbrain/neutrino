#pragma once

#include "picture.hh"

namespace demoscene {

/// FONT.LBM, SLIDE's font of 48 characters, the file Bjarke Viksoe's STARWAR2 loads: a 320x200
/// picture, the characters in cells of 32x32, ten a row in the order
/// "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!.?:-()*,`/ ", each drawn in its cell's left 24 pixels in
/// colours 0 to 6. Decoded once, at the first call.
/// @throws std::runtime_error for a file that does not decode.
[[nodiscard]] const picture& slide_font();

} // namespace demoscene
