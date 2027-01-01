#include "solids.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 49,
    .name = "Shaded Solids",
    .summary = "Solids filled, shaded and lit in 3D",
    .original_file = "3DCUBE.PAS, 3DCUBESH.PAS, 3DHEXASH.PAS, 3DHOLESH.PAS, 3DL4A.PAS (1994), 3D_13H.PAS, "
                     "3D_LINE.PAS, 3D_TMAP1.PAS (1995), hiddenlinecube.cpp, flatcube.cpp, flatshadedcube.cpp, "
                     "gouraudcube.cpp, phongcube.cpp (retro-demoeffects) & DEMO1.C (X-Sharp 21, 1992)",
    .author = "Bas van Gaalen, Jeroen Bouwens, Johan Gardhage & Michael Abrash",
    .math_formula = "x' = 160 + d·x / (d - z): faces sorted by their mean depth, filled far to near",
    .description = "Solids turning in 3D: Bas van Gaalen's filled and shaded by depth, Jeroen Bouwens's cube "
                   "shaded corner to corner, Johan Gardhage's cube from hidden lines through flat, Gouraud "
                   "and Phong shading, and Michael Abrash's ball lit by spotlights.",
    .controls_hint = "Space: Next Solid | M: Next Object (3D_13H, 3D_LINE) | 0, 1, 2: Spotlights, B: Ambient Light, "
                     "Arrows: Move, A/T: Away/Toward, S: Spin Axis (DEMO1)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_filled_cube, make_depth_shaded_cube, make_depth_shaded_hexagon, make_holed_hexagon,
            make_filled_letters, make_depth_shaded_objects, make_hidden_lines, make_depth_gouraud_cube,
            make_hidden_line_cube, make_flat_colored_cube, make_flat_shaded_cube, make_gouraud_shaded_cube,
            make_phong_shaded_cube, make_spotlit_ball});
    }}};
} // namespace

} // namespace demoscene
