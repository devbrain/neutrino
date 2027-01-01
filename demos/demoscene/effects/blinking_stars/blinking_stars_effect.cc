#include "blinking_stars.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 32,
    .name = "Blinking / Twinkling Stars",
    .summary = "Stars brightening and fading at random",
    .original_file = "GFXFX2's STARS.PAS (1995) & the gallery's own, after STARS2.PAS (1995)",
    .author = "Bas van Gaalen & the gallery, after Bas van Gaalen",
    .math_formula = "pixel = mask[phase > 10, x, y] + col + phase",
    .description = "Bas van Gaalen's starry sky: stars lighting up at random, brightening and fading through 21 "
                   "steps in six colours, then the gallery's own twinkling stars with constellation lines and "
                   "shooting stars.",
    .controls_hint = "Space: Next Sky | Enter: a Key (STARS) | M: Sky Mode, +/-: Star Count, S: Shooting Star, "
                     "C: Theme, R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_starry_sky, make_twinkling_constellations});
    }}};
} // namespace

} // namespace demoscene
