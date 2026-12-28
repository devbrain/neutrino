#pragma once

#include "../effect_base.hh"

#include <memory>

namespace demoscene {

// The fire card's effects, a source each, in the order the card shows them: Bas van Gaalen's
// burning cube (1994), Johan Gardhage's (retro-demoeffects), then the gallery's own.

/// 3D_FCUBE: a cube of filled faces turning and wandering, its colours fading up as fire.
[[nodiscard]] std::unique_ptr <effect_base> make_fired_cube();
/// firecube.cpp: a wireframe cube whose edges burn, rising through a blur.
[[nodiscard]] std::unique_ptr <effect_base> make_firecube();
/// The gallery's own: a convection automaton with wind, cooling, bursts and three emitters.
[[nodiscard]] std::unique_ptr <effect_base> make_convection_fire();

} // namespace demoscene
