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
    .original_file = "the gallery's own, after dotflag.cpp (retro-demoeffects), then dotflag.cpp itself & "
                     "EFFECT.PAS (1994)",
    .author = "the gallery, after Johan Gardhage, then Johan Gardhage & Bas van Gaalen",
    .math_formula = "z = A·u^¾·(¾·sin(9.5u - ωt) + ¼·cos(6v + 4u - 2.2t)); colour = base + 8·cos(9.5u - ωt)",
    .description = "The gallery's own cloth of 80x50 dots waving on travelling sines, Johan Gardhage's Swedish "
                   "flag as dots on a sine, and Bas van Gaalen's logo of dots smeared into ribbons by two sines.",
    .controls_hint = "Space: Next Flag | P: Flag Pattern | Up/Down: Wind Speed | +/-: Wave Amplitude | "
                     "R: Reset (the cloth) | Enter: a Key (EFFECT)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_waving_flag, make_dotflag, make_logo_smear});
    }}};
} // namespace

} // namespace demoscene
