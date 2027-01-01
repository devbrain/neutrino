#include "coppers.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 9,
    .name = "Rainbow Copper Bars",
    .summary = "Copper bars mixing colours as they cross",
    .original_file = "COPPER5.PAS, COPPER.PAS, COPPER2.PAS, COPPER3.PAS & COPPER4.PAS (1994), GFXFX2's COPPER3.PAS "
                     "& COPPER4.PAS (1995)",
    .author = "Bas van Gaalen",
    .math_formula = "line stab[t + 25n] + i: channel n = i, then 63 - i",
    .description = "Bas van Gaalen's coppers: red, green and blue bars that mix where they cross, bars that "
                   "grow a colour longer each, and those bars as a still backdrop under a title, the mixing bars "
                   "steeper, and behind text in a rainbow of its own, then the gallery's own metallic bars over "
                   "a mirror floor.",
    .controls_hint = "Space: Next Copper | T: Next Program (COPPER, COPPER2, COPPER3 of 1994) | "
                     "Enter: a Key (COPPER4 of 1994) | "
                     "Up/Down: Bar Count, Left/Right: Speed, P: Palette, M: Floor Mirror, R: Reset (the gallery's "
                     "own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_color_mix_copper, make_growing_bands_copper, make_dithered_copper, make_sharp_bars_copper,
            make_text_copper, make_metallic_copper});
    }}};
} // namespace

} // namespace demoscene
