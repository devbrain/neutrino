#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The shaded bobs card's effects, a source each, in the order the card shows them: the gallery's
// own after Bas van Gaalen's SHADEBOB (1994), then Johan Gardhage's (retro-demoeffects).

/// The gallery's own, after SHADEBOB: two bobs added into the screen along Lissajous paths, their
/// sums wrapping at 64 into bands.
[[nodiscard]] std::unique_ptr <effect_base> make_shade_bobs();
/// dottorus2.cpp: a torus of bobs turning in a blurred, dimming screen.
[[nodiscard]] std::unique_ptr <effect_base> make_glowing_torus();

} // namespace demoscene
