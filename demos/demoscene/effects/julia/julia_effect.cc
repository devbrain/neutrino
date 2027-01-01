#include "julias.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 11,
    .name = "Realtime Julia Fractal",
    .summary = "Julia sets morphing, a Mandelbrot zoom",
    .original_file = "FRACTAL3.PAS & FRACZOOM.PAS (1994) & mandelbrot.cpp (retro-demoeffects)",
    .author = "Bas van Gaalen & Johan Gardhage",
    .math_formula = "z_{n+1} = z_n^2 + c; z, c ∈ ℂ; euler::complex<float>; |z|² ≤ 4",
    .description = "Bas van Gaalen's Julia set in real time, its orbit morphing, and his precomputed Julia "
                   "zoom played back and forth, then Johan Gardhage's Mandelbrot set zooming into its edge.",
    .controls_hint = "Space: Next Fractal | Arrows: Pan, W/S: Zoom, O: Morph Orbit, 1..4: Seeds, R: Reset "
                     "(FRACTAL3) | Enter: a Key (FRACZOOM)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_realtime_julia, make_julia_zoom, make_mandelbrot});
    }}};
} // namespace

} // namespace demoscene
