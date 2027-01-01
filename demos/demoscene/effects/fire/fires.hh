#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The fire card's effects, a source each, in the order the card shows them: Bas van Gaalen's
// burning cube (1994), Johan Gardhage's (retro-demoeffects), Pierre-Jean Turpeau's
// (oldskewlish), Frank Jan Sorensen's BURN, then the gallery's own.

/// 3D_FCUBE: a cube of filled faces turning and wandering, its colours fading up as fire.
[[nodiscard]] std::unique_ptr <effect_base> make_fired_cube();
/// firecube.cpp: a wireframe cube whose edges burn, rising through a blur.
[[nodiscard]] std::unique_ptr <effect_base> make_burning_wireframe();
/// firelogo.cpp: a word set on fire, its letters seeding the flames that rise off them.
[[nodiscard]] std::unique_ptr <effect_base> make_burning_text();
/// fire.cpp: the plain fire, an 8-pixel blur carrying the heat up.
[[nodiscard]] std::unique_ptr <effect_base> make_eight_neighbour_fire();
/// fire: a four-pixel mean fire, copied up a row and dimmed to burn taller.
[[nodiscard]] std::unique_ptr <effect_base> make_taller_fire();
/// BURN: a fire lit by matches and put out by water, its pixels rising and drifting at random.
[[nodiscard]] std::unique_ptr <effect_base> make_burn();
/// The gallery's own: a convection automaton with wind, cooling, bursts and three emitters.
[[nodiscard]] std::unique_ptr <effect_base> make_convection_fire();

} // namespace demoscene
