#include "flags.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 44,
    .name = "3D Waving Cloth & Dot Flag",
    .summary = "Cloth and dot flags waving in the wind",
    .original_file = "dotflag.cpp (Johan Gardhage) & EFFECT.PAS (Bas van Gaalen, 1994)",
    .author = "Johan Gardhage & Bas van Gaalen",
    .math_formula = "z = A·sin(k1·u - ω·t) + B·cos(k2·v + φ); I_col = col_base + crest_specular",
    .description = "4,000-node particle cloth lattice billowing in turbulent wind with specular wave crests, the "
                   "Swedish flag as dots on a sine, and a logo of dots smeared into ribbons by two sines.",
    .controls_hint = "Space: Next Flag | P: Flag Pattern | Up/Down: Wind Speed | +/-: Wave Amplitude | "
                     "R: Reset (the cloth) | Enter: a Key (EFFECT)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_waving_flag, make_dotflag, make_logo_smear});
    }}};
} // namespace

} // namespace demoscene
