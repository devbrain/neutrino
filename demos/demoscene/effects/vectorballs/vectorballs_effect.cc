#include "vectorballs.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 21,
    .name = "3D Vectorballs",
    .summary = "Balls morphing between 3D shapes",
    .original_file = "VECTBALL.PAS (Maple Leaf, 1996-97)",
    .author = "Maple Leaf (Gruian Radu)",
    .math_formula = "X = 160 + 250x/z, Y = 100 − 14·(250y/z)/16, (x, y, z) turned by θ about z and φ about x, "
                    "256·sin and 256·cos per degree; each ball steps 1 a pass to the next form",
    .description = "Maple Leaf's 48 balls morphing through eight shapes, then rising and falling in a fountain, "
                   "then the gallery's own vectorballs, shaded spheres turning with a quaternion.",
    .controls_hint = "Space: Next Balls | Enter: a Key (VECTBALL) | M: Shape (Cube, Double Helix, Torus), C: Theme, "
                     "Arrows: Rotate, W/S: Zoom, R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_morphing_balls, make_shaded_balls});
    }}};
} // namespace

} // namespace demoscene
