#include "coppers.hh"
#include "../variants_effect.hh"
#include "../../effects.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 9,
    .name = "Rainbow Copper Bars",
    .original_file = "COPPER5.PAS (1994)",
    .author = "Bas van Gaalen",
    .math_formula = "line stab[t + 25n] + i: channel n = i, then 63 - i",
    .description = "Bas van Gaalen's colour-mix copper: red, green and blue bars that mix where they cross, "
                   "then the gallery's own metallic bars over a mirror floor.",
    .controls_hint = "Space: Next Copper | Up/Down: Bar Count, Left/Right: Speed, P: Palette, M: Floor Mirror, "
                     "R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<variants_effect>(std::vector<variants_effect::make_variant>{
            make_color_mix_copper, make_metallic_copper});
    }}};
} // namespace

} // namespace demoscene
