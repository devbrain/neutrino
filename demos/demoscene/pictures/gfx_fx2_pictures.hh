#pragma once

#include "picture.hh"

namespace demoscene {

/// BOTS.PCX, the 320x200 picture of robots Bas van Gaalen's GFXFX2 (public domain) loads.
/// Decoded once, at the first call.
[[nodiscard]] const picture& bots_picture();

/// GFXFX2.CEL, the collection's 101x21 logo, an Autodesk Animator CEL, as 3D_STARS loads it.
/// Decoded once, at the first call.
[[nodiscard]] const picture& gfx_fx2_logo();

/// GFXFX2.PCX, the collection's 320x200 picture of six tiles spelling GFX FX2, as 3D_TMAP2 and
/// 3D_TMAP3 load it. Decoded once, at the first call.
[[nodiscard]] const picture& gfx_fx2_tiles();

/// EXPLORER.INC, the collection's 157x41 logo of the word "Explorer", as STRETCH includes it: its
/// constants pal and pic. Read once, at the first call.
[[nodiscard]] const picture& explorer_logo();

} // namespace demoscene
