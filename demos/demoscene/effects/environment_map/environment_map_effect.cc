#include "environment_maps.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 27,
    .name = "Environment-Mapped 3D Objects",
    .summary = "Objects lit from environment maps",
    .original_file = "TEX.PAS, TEX3.PAS & 3D/TEX.PAS (Daniel Vollmer, 1996), & the gallery's own, after "
                     "environcube.cpp (retro-demoeffects)",
    .author = "Daniel Vollmer, & the gallery, after Johan Gardhage",
    .math_formula = "X = 160 + 128x/(z + 40), Y = 100 + 128y/(z + 40); environment at (n + 1)·16384; colour = "
                    "shade[texel][environment], nearest first by the depth buffer",
    .description = "Daniel Vollmer's objects turning, texture-mapped and lit from an environment map over a depth "
                   "buffer, then wobbling, then for red and blue glasses, then the gallery's own chrome polyhedra "
                   "after Johan Gardhage's, sphere-mapped.",
    .controls_hint = "Space: Next Program | O: Object (TEX, TEX3, 3D/TEX) | D: Double, T: Two Colours (TEX3) | "
                     "W: Wobble (3D/TEX) | M: Shape (Cube, Octahedron, Hex Prism), C: EnvMap, Arrows: Rotate, "
                     "W/S: Zoom, R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_textured_objects, make_wobbling_objects, make_anaglyph_objects, make_chrome_polyhedra});
    }}};
} // namespace

} // namespace demoscene
