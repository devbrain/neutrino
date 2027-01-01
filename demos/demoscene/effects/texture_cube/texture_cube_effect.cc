#include "texture_cubes.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 42,
    .name = "3D Texture-Mapped Cube",
    .summary = "Cubes mapped with textures and plasma",
    .original_file = "3D_TMAP2.PAS & 3D_TMAP3.PAS (Jeroen Bouwens & Bas van Gaalen, 1994) & plasmacube.cpp, "
                     "scrollercube.cpp (retro-demoeffects)",
    .author = "Jeroen Bouwens, Bas van Gaalen & Johan Gardhage",
    .math_formula = "u(x) = u_L + (x - x_L)·du; v(x) = v_L + (x - x_L)·dv; c = tex[u & 63, v & 63]",
    .description = "A cube of affine texture-mapped triangles lit by Lambert's law; cubes mapped with a plasma and "
                   "a scroll text; and a cube of tiles, darker as they are farther, each zooming in and out.",
    .controls_hint = "Space: Next Cube | T: Texture Theme | L: Toggle Lighting | Arrows: Rotate 3D | W/S: Zoom | "
                     "R: Reset (the first)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_texture_cube, make_plasma_textured_cube, make_scroll_textured_cube, make_gouraud_texture_cube});
    }}};
} // namespace

} // namespace demoscene
