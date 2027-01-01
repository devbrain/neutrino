#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// Card 27's programs, a source each, in the order its Space shows them.

/// TEX.PAS: an object turning, environment- and texture-mapped over a depth buffer.
[[nodiscard]] std::unique_ptr <effect_base> make_textured_objects();
/// TEX3.PAS: TEX's objects wobbling, drawn twice and in two colours at keys.
[[nodiscard]] std::unique_ptr <effect_base> make_wobbling_objects();
/// 3D/TEX.PAS: TEX's objects for red and blue glasses, each eye's view on every other column.
[[nodiscard]] std::unique_ptr <effect_base> make_anaglyph_objects();
/// The gallery's own chrome polyhedra, after environcube.cpp: polyhedra turning, sphere-mapped.
[[nodiscard]] std::unique_ptr <effect_base> make_chrome_polyhedra();

} // namespace demoscene
