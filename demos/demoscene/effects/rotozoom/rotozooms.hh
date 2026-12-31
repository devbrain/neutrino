#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The rotozoom card's effects, a source each, in the order the card shows them: Stefan
// Ohrhallinger's, then the gallery's own.

/// TEXTURE: AARDVARK's mascot tiled over the whole screen, turning and shrinking.
[[nodiscard]] std::unique_ptr <effect_base> make_texture_screen();
/// The gallery's own: an affine rotozoomer over procedural textures.
[[nodiscard]] std::unique_ptr <effect_base> make_rotozoomer();

} // namespace demoscene
