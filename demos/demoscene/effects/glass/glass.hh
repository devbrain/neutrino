#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The glass card's effects, a source each, in the order the card shows them: David Dahl's, then
// the gallery's own.

/// TRNSVECT: three see-through facets ORed into the palette index over a scrolling grey grid.
[[nodiscard]] std::unique_ptr <effect_base> make_transparent_vectors();
/// The gallery's own: additive translucent glass polyhedra after Bas van Gaalen's 3D_TRANS.PAS.
[[nodiscard]] std::unique_ptr <effect_base> make_trans_glass3d();

} // namespace demoscene
