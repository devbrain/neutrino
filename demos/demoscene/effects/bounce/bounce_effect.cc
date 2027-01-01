#include "bounces.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 17,
    .name = "Bouncing Physics Spheres",
    .summary = "Balls that bounce, squash and wobble",
    .original_file = "the gallery's own, after BOUNCE.PAS (1994), & bball (oldskewlish)",
    .author = "the gallery, after Bas van Gaalen, & Pierre-Jean Turpeau",
    .math_formula = "y(t) = y₀ + v·t - ½g·t²; v' = -e·v; Squash: rx·ry = R²",
    .description = "The gallery's own balls after Bas van Gaalen's, bouncing under gravity, squashing as they land, "
                   "then Pierre-Jean Turpeau's jelly ball wobbling as a damped spring.",
    .controls_hint = "Space: Next Ball | D: Drop Ball, Up/Down: Gravity, Left/Right: Restitution, "
                     "R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_bouncing_spheres, make_jelly_ball});
    }}};
} // namespace

} // namespace demoscene
