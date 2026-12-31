#include "rotozooms.hh"
#include "../../gallery/effects.hh"

#include <memory>

namespace demoscene {

namespace {
const registration card{{
    .number = 25,
    .name = "Texture Rotozoomer",
    .original_file = "rotozoom.cpp (retro-demoeffects & oldskewlish)",
    .author = "Johan Gardhage & Pierre-Jean Turpeau",
    .math_formula = "[u, v]ᵀ = (1/z)·R(θ)·[x - x_c, y - y_c]ᵀ + [u₀, v₀]ᵀ",
    .description = "Infinite plane affine texture rotozoomer with constant-differential scanline stepping and "
                   "procedural textures.",
    .controls_hint = "Left/Right: Spin | Up/Down: Zoom | Space: Texture | C: Theme | R: Reset",
    .make_effect = make_rotozoomer}};
} // namespace

} // namespace demoscene
