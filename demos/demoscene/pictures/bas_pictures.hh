#pragma once

#include "picture.hh"

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

/// The values of the typed constant @p name, an array of bytes, in the Pascal source @p source:
/// the decimal or $-hexadecimal numbers listed between the parentheses after its '=', comments
/// in braces left out.
/// @throws std::runtime_error for a source with no such constant, or whose list holds something
///         other than bytes and commas.
[[nodiscard]] std::vector <std::uint8_t> pascal_bytes(std::span <const std::uint8_t> source, std::string_view name);

/// BOTS.PCX, the 320x200 picture of robots Bas van Gaalen's GFXFX2 (public domain) loads.
/// Decoded once, at the first call.
[[nodiscard]] const picture& bots_picture();

/// GFXFX2.CEL, the collection's 101x21 logo, an Autodesk Animator CEL, as 3D_STARS loads it.
/// Decoded once, at the first call.
[[nodiscard]] const picture& gfxfx2_logo();

/// GFXFX2.PCX, the collection's 320x200 picture of six tiles spelling GFX FX2, as 3D_TMAP2 and
/// 3D_TMAP3 load it. Decoded once, at the first call.
[[nodiscard]] const picture& gfxfx2_picture();

/// EXPLORER.INC, the collection's 157x41 logo of the word "Explorer", as STRETCH includes it: its
/// constants pal and pic. Read once, at the first call.
[[nodiscard]] const picture& explorer_logo();

} // namespace demoscene
