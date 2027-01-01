#include "moires.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 34,
    .name = "Moiré Optical Interference",
    .summary = "Rings interfering into moiré fringes",
    .original_file = "MODEX.PAS (Bas van Gaalen, 1994), HICOL2.PAS (Daniel Vollmer, 1996) & the gallery's own, "
                     "after moire.c (Pierre-Jean Turpeau, 2019)",
    .author = "Bas van Gaalen, Daniel Vollmer & the gallery, after Pierre-Jean Turpeau",
    .math_formula = "r_k = √((x-x_k)² + (y-y_k)²); val = (x² ± y²) mod 128 or S[r_k² / 8] or (r₁ ⊕ r₂) or "
                    "Σ sin(ω_k r_k)",
    .description = "Bas van Gaalen's two zone plates sliding against a split screen, Daniel Vollmer's three sets of "
                   "rings in red, green and blue scanlines mixing into colour, then the gallery's own concentric "
                   "waves interfering as moiré fringes.",
    .controls_hint = "Space: Next Moiré | Enter: a Key (MODEX) | M: Interference Mode, Arrows: Move Center 1, "
                     "+/-: Density, C: Theme, R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(
            std::vector <variants_effect::make_variant>{make_zone_plates, make_high_colour, make_moire});
    }}};
} // namespace

} // namespace demoscene
