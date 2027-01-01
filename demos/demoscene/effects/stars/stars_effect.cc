#include "stars.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 6,
    .name = "3D Warp Starfield",
    .summary = "Warp stars, star boxes and parallax",
    .original_file = "STARS.PAS, ROT2.PAS & 3D_STARS.PAS (1994-1995), stars.cpp & stars3.cpp "
                     "(retro-demoeffects) & starfld (oldskewlish)",
    .author = "Bas van Gaalen, Johan Gardhage & Pierre-Jean Turpeau",
    .math_formula = "x' = xc + x·D / z; y' = yc + y·D / z; z ← z - v·dt",
    .description = "The gallery's own warp starfield with streaks, after Bas van Gaalen's STARS; his turning box "
                   "of stars and his stars round a logo; Johan Gardhage's three-layer parallax and tumbling cube "
                   "of stars; then Pierre-Jean Turpeau's star trails.",
    .controls_hint = "Space: Next Starfield | Up/Down: Warp Speed, H: Boost, R: Reset (the gallery's own) | "
                     "Enter: a Key (ROT2, 3D_STARS) | T: Trails (starfld)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_warp_starfield, make_rotating_starfield, make_logo_stars, make_parallax_stars, make_tumbling_stars,
            make_trail_stars});
    }}};
} // namespace

} // namespace demoscene
