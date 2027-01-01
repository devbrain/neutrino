#include "wormholes.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 1,
    .name = "Wormhole",
    .summary = "Rings and dots flying down a wormhole",
    .original_file = "WORMHOLE.PAS & WORMHOL1.PAS (1994) & wormhole.cpp (retro-demoeffects)",
    .author = "Bas van Gaalen (homage to Future Crew) & Johan Gardhage",
    .math_formula = "Polar rings: P(r, θ) = Center(t, r) + (r·cos θ, r·sin θ)",
    .description = "Rings along a curve after Bas van Gaalen's WORMHOLE, his rings of dots on his sines, then "
                   "Johan Gardhage's tile scrolled through a ring map.",
    .controls_hint = "Space: Next Wormhole | Arrows: Sway & Speed, R: Reset (the gallery's own) | "
                     "Enter: a Key (WORMHOL1)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_ring_wormhole, make_dot_wormhole, make_index_wormhole});
    }}};
} // namespace

} // namespace demoscene
