#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The particles card's effects, a source each, in the order the card shows them: Johan
// Gardhage's explosions (retro-demoeffects), then Pierre-Jean Turpeau's flows (oldskewlish).

/// particles.cpp: 6000 particles bursting from a point, falling and bouncing, blurred to a glow.
[[nodiscard]] std::unique_ptr <effect_base> make_exploding_particles();
/// particle: a fountain of particles, a liquid flow or one in a steady wind, in three brushes.
[[nodiscard]] std::unique_ptr <effect_base> make_particle_flows();

} // namespace demoscene
