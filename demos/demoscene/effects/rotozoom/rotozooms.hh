#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The rotozoom card's effects, a source each, in the order the card shows them: Stefan
// Ohrhallinger's, Daniel Vollmer's, then the gallery's own.

/// TEXTURE: AARDVARK's mascot tiled over the whole screen, turning and shrinking.
[[nodiscard]] std::unique_ptr <effect_base> make_shrinking_rotozoom();
/// LABER: an XOR pattern turning and zooming, an eighth or a quarter of it redrawn a frame, so it smears.
[[nodiscard]] std::unique_ptr <effect_base> make_smeared_rotozoom();
/// The gallery's own: an affine rotozoomer over procedural textures.
[[nodiscard]] std::unique_ptr <effect_base> make_rotozoomer();

} // namespace demoscene
