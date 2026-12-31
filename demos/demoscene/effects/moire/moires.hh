#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The moiré card's effects, a source each, in the order the card shows them: the gallery's own.

/// The gallery's own: rings about moving centres, interfering as XOR fringes, waves or a lattice.
[[nodiscard]] std::unique_ptr <effect_base> make_moire();

} // namespace demoscene
