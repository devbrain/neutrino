#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The moiré card's effects, a source each, in the order the card shows them: Bas van Gaalen's
// MODEX, Daniel Vollmer's HICOL2, then the gallery's own.

/// MODEX: two zone plates, the display sliding over one while a split screen of the other moves.
[[nodiscard]] std::unique_ptr <effect_base> make_zone_plates();

/// HICOL2: three sets of rings in red, green and blue scanlines that mix into colour.
[[nodiscard]] std::unique_ptr <effect_base> make_high_colour();

/// The gallery's own: rings about moving centres, interfering as XOR fringes, waves or a lattice.
[[nodiscard]] std::unique_ptr <effect_base> make_moire();

} // namespace demoscene
