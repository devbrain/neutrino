#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The bounce card's effects, a source each, in the order the card shows them: the gallery's own
// after Bas van Gaalen's BOUNCE (1994), then Pierre-Jean Turpeau's (oldskewlish).

/// The gallery's own, after BOUNCE: balls bouncing with restitution, squash and stretch and shadows.
[[nodiscard]] std::unique_ptr <effect_base> make_bouncing_spheres();
/// bball: a jelly ball bouncing for ever, flattening on the floor and wobbling as it rises.
[[nodiscard]] std::unique_ptr <effect_base> make_jelly_ball();

} // namespace demoscene
