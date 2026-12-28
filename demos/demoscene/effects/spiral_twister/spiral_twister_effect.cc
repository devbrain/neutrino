#include "spirals.hh"
#include "../variants_effect.hh"
#include "../../effects.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 19,
    .name = "Spiral & Twister",
    .original_file = "SPIRAL.PAS & SCR_SPRL.PAS (1994-1995)",
    .author = "Bas van Gaalen",
    .math_formula = "(x + k, s[x]) = glyph row x, bit 7-k; s = sine",
    .description = "Bas van Gaalen's spiral scrollers, glyph rows strung along a sine, still and moving, then "
                   "the gallery's own twisting column, polar spiral and sine ribbon.",
    .controls_hint = "Space: Next Spiral | M: Mode, C: Palette, Up/Down: Twist, Left/Right: Speed, R: Reset "
                     "(the gallery's own)",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<variants_effect>(std::vector<variants_effect::make_variant>{
            make_spiral_scroller, make_amiga_spiral_scroller, make_spiral_twister});
    }}};
} // namespace

} // namespace demoscene
