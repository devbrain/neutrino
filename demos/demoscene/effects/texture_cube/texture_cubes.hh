#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The texture cube card's effects, a source each, in the order the card shows them.

/// A cube of textured triangles under a light, its textures on a key.
[[nodiscard]] std::unique_ptr <effect_base> make_texture_cube();
/// plasmacube.cpp: a cube mapped with a plasma redrawn every frame.
[[nodiscard]] std::unique_ptr <effect_base> make_plasma_textured_cube();
/// scrollercube.cpp: a cube mapped with a scroll text moving across it.
[[nodiscard]] std::unique_ptr <effect_base> make_scroll_textured_cube();
/// 3D_TMAP3: a cube of GFX FX2's tiles, darker as they are farther, their corners breathing.
[[nodiscard]] std::unique_ptr <effect_base> make_gouraud_texture_cube();

} // namespace demoscene
