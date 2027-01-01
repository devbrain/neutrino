#include "lissajous.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 14,
    .name = "Phosphor Lissajous Trails",
    .summary = "Lissajous knots of glowing dots",
    .original_file = "the gallery's own, after FADEPLOT.PAS; PLOT.PAS & DOTS3.PAS (1994), linedance2.cpp "
                     "(retro-demoeffects) & lissajou (oldskewlish)",
    .author = "Bas van Gaalen, Johan Gardhage & Pierre-Jean Turpeau",
    .math_formula = "x(t)=Ax·sin(ωx·t+φ); y(t)=Ay·sin(ωy·t); z(t)=Az·cos(ωz·t); P(t) ← P(t) - decay",
    .description = "The gallery's own phosphor knots after Bas van Gaalen's FADEPLOT, his chain of dot shades and "
                   "random dot figures, Johan Gardhage's curve of dots, then Pierre-Jean Turpeau's knots of additive "
                   "splats.",
    .controls_hint = "Space: Next Curve | Left/Right: Rotate, Up/Down: Decay, W/S: Zoom, K: Knot, C: Phosphor, "
                     "R: Reset (the phosphor knots) | Enter: a Key (PLOT, DOTS3) | K: Knot, Enter: Pause, "
                     "A: Trails (lissajou)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_phosphor_lissajous, make_dot_chain, make_dot_figures, make_sine_curve, make_knot_splats});
    }}};
} // namespace

} // namespace demoscene
