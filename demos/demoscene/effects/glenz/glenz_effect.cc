#include "glenzes.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 41,
    .name = "3D Glenz Vector Polyhedron",
    .summary = "Glassy solids whose faces add up",
    .original_file = "glenzcube.cpp & glenzshadedcube.cpp (Johan Gardhage & Red Sector Amiga)",
    .author = "Red Sector & Johan Gardhage",
    .math_formula = "P' = M·P; fb[y, x] = min(255, fb[y, x] + facet_intensity)",
    .description = "Translucent 3D crystal polyhedron with additive blending revealing internal geometry and "
                   "overlapping facet seams, a cube with a pyramid on each face adding up to reds and whites, "
                   "and a glenz cube lit from the viewer, its back faces at half the light.",
    .controls_hint = "Space: Next Glenz | P: Polyhedron Type | C: Palette Theme | Arrows: Rotate 3D | W/S: Zoom | "
                     "R: Reset (the polyhedra)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_glenz_vector, make_glenzcube, make_glenzshadedcube});
    }}};
} // namespace

} // namespace demoscene
