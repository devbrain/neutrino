#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The blinking stars card's effects, a source each, in the order the card shows them: Bas van
// Gaalen's STARS (1995), then the gallery's own.

/// STARS: 100 stars lighting up at random places, brightening and fading in six colours.
[[nodiscard]] std::unique_ptr <effect_base> make_starry_sky();
/// The gallery's own, after STARS2: twinkling stars, constellation lines and shooting stars.
[[nodiscard]] std::unique_ptr <effect_base> make_twinkling_constellations();

} // namespace demoscene
