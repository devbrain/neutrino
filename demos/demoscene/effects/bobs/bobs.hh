#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The shaded bobs card's effects, a source each, in the order the card shows them: Bas van
// Gaalen's (1994), then Johan Gardhage's (retro-demoeffects).

/// SHADEBOB: translucent bobs added up along Lissajous paths into glowing ribbons.
[[nodiscard]] std::unique_ptr <effect_base> make_shade_bobs();
/// dottorus2.cpp: a torus of bobs turning in a blurred, dimming screen.
[[nodiscard]] std::unique_ptr <effect_base> make_glowing_torus();

} // namespace demoscene
