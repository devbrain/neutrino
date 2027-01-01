#include "glass.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 15,
    .name = "3D Translucent Glass",
    .summary = "See-through glass solids over a grid",
    .original_file = "TRNSVECT.PAS (David Dahl, 1994) & the gallery's own, after 3D_TRANS.PAS & 3D_HOLE.PAS (1994)",
    .author = "David Dahl; the gallery, after Bas van Gaalen",
    .math_formula = "I(x, y) = B(x, y) | 32·f1 | 64·f2 | 128·f3; I(x, y) = min(255, I + I_poly)",
    .description = "David Dahl's see-through facets ORed over a scrolling grey grid, then the gallery's own "
                   "additive glass polyhedra after Bas van Gaalen's.",
    .controls_hint = "Space: Next Glass | Enter: a Key (TRNSVECT) | Arrows: Rotate, W/S: Zoom, "
                     "P: Shape (Cube, Octahedron, Torus), C: Tint, R: Reset (the polyhedra)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_transparent_vectors, make_trans_glass3d});
    }}};
} // namespace

} // namespace demoscene
