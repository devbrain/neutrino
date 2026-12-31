#include "moires.hh"
#include "../../gallery/effects.hh"

#include <memory>

namespace demoscene {

namespace {
const registration card{{
    .number = 34,
    .name = "Moiré Optical Interference",
    .original_file = "moire.c (Pierre-Jean Turpeau, 2019)",
    .author = "Pierre-Jean Turpeau",
    .math_formula = "r_k = √((x-x_k)² + (y-y_k)²); val = (r₁ ⊕ r₂) or Σ sin(ω_k r_k)",
    .description = "Analytical concentric wave centers generating animated hyperbolic and elliptical moiré fringes.",
    .controls_hint = "Space: Interference Mode | Arrows: Move Center 1 | +/-: Density | C: Theme | R: Reset",
    .make_effect = make_moire}};
} // namespace

} // namespace demoscene
