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
    .original_file = "the gallery's own, after FRACTAL3.PAS (1994); FRACZOOM.PAS (1994) & mandelbrot.cpp "
                     "(retro-demoeffects)",
    .author = "Bas van Gaalen & Johan Gardhage",
    .math_formula = "z_{n+1} = z_n^2 + c; z, c ∈ ℂ; |z|² ≤ 4",
    .description = "The gallery's own Julia set in real time, its c moving on an orbit, Bas van Gaalen's "
                   "precomputed Julia zoom played back and forth, then Johan Gardhage's Mandelbrot set zooming "
                   "into its edge.",
    .controls_hint = "Space: Next Fractal | Arrows: Pan, W/S: Zoom, O: Morph Orbit, 1..4: Seeds, R: Reset "
                     "(the gallery's own) | Enter: a Key (FRACZOOM)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_realtime_julia, make_julia_zoom, make_mandelbrot});
    }}};
} // namespace

} // namespace demoscene
