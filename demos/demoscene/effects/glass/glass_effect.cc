#include "glass.hh"
#include "../../gallery/effects.hh"

#include <memory>

namespace demoscene {

namespace {
const registration card{{
    .number = 15,
    .name = "3D Translucent Glass",
    .original_file = "3D_TRANS.PAS & 3D_HOLE.PAS (1994)",
    .author = "Bas van Gaalen",
    .math_formula = "I(x, y) = min(255, I + I_poly); v' = q · v · q⁻¹",
    .description = "Additive translucent glass polyhedra with glowing edge highlights and specular shine.",
    .controls_hint = "Arrows: Rotate | W/S: Zoom | Space: Shape (Cube, Octahedron, Torus) | C: Tint | R: Reset",
    .make_effect = make_trans_glass3d}};
} // namespace

} // namespace demoscene
