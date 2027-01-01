#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The sprites card's effects, a source each, in the order the card shows them: the gallery's own
// after SPRITES2, Bas van Gaalen's (1994-1995), then Pierre-Jean Turpeau's (oldskewlish).

/// The gallery's own, after SPRITES2: 100 translucent RGB sprites over a backdrop, their colours combined by bits.
[[nodiscard]] std::unique_ptr <effect_base> make_multi_sprites();
/// SPRITES: ten rings bouncing at random speeds over a scrolling pattern of squares.
[[nodiscard]] std::unique_ptr <effect_base> make_ring_sprites();
/// SPRITES1: 100 balls on sums of a sine and a cosine over a diagonal gradient.
[[nodiscard]] std::unique_ptr <effect_base> make_ball_sprites();
/// SPRITES3: 200 solid 3x3 sprites on sums of a sine and a cosine over diagonal bands.
[[nodiscard]] std::unique_ptr <effect_base> make_solid_sprites();
/// bobs: a growing snake of shaded bobs on sums of sines.
[[nodiscard]] std::unique_ptr <effect_base> make_bob_snake();

} // namespace demoscene
