#include "spirals.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 19,
    .name = "Spiral & Twister",
    .summary = "Text on spirals and twisting bars",
    .original_file = "SPIRAL.PAS & SCR_SPRL.PAS (1994-1995), twister2.cpp (retro-demoeffects) & twister "
                     "(oldskewlish)",
    .author = "Bas van Gaalen, Johan Gardhage & Pierre-Jean Turpeau",
    .math_formula = "(x + k, s[x]) = glyph row x, bit 7-k; s = sine",
    .description = "Bas van Gaalen's spiral scrollers, glyph rows strung along a sine, still and moving, Johan "
                   "Gardhage's text round a twisting bar, Pierre-Jean Turpeau's outlined twister, then the "
                   "gallery's own twisting column, polar spiral and sine ribbon.",
    .controls_hint = "Space: Next Spiral | T: Style (twister) | M: Mode, C: Palette, Up/Down: Twist, "
                     "Left/Right: Speed, R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_spiral_scroller, make_amiga_spiral_scroller, make_twist_scroller, make_outlined_twister,
            make_spiral_twister});
    }}};
} // namespace

} // namespace demoscene
