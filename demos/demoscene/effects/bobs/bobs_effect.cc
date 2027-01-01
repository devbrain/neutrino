#include "bobs.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 4,
    .name = "Translucent Shaded Bobs",
    .summary = "Glowing bobs weaving ribbons and a torus",
    .original_file = "the gallery's own, after SHADEBOB.PAS (1994), & dottorus2.cpp (retro-demoeffects)",
    .author = "the gallery, after Bas van Gaalen, & Johan Gardhage",
    .math_formula = "P(x, y) ← (P(x, y) + Stamp(u, v)) mod 64; Lissajous: (A·cos(ω₁t), B·sin(ω₂t))",
    .description = "The gallery's own bobs after Bas van Gaalen's, added along crossing paths into bands of "
                   "colour, then Johan Gardhage's torus of bobs added into a blurred, dimming screen.",
    .controls_hint = "Space: Next Bobs | C: Clear Canvas, D: Toggle Decay, Up/Down: Speed, R: Reset "
                     "(the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_shade_bobs, make_glowing_torus});
    }}};
} // namespace

} // namespace demoscene
