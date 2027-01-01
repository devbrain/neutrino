#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The shaded solids card's effects, a source each, in the order the card shows them: Bas van
// Gaalen's programs (1994-1995), Jeroen Bouwens's on Bas's units (1995), Johan Gardhage's
// (retro-demoeffects), then Michael Abrash's X-Sharp demo (1992).

/// 3DCUBE: a cube's three nearest faces filled in their own colours, never cleared.
[[nodiscard]] std::unique_ptr <effect_base> make_filled_cube();
/// 3DCUBESH: the cube's three nearest faces shaded by their depth.
[[nodiscard]] std::unique_ptr <effect_base> make_depth_shaded_cube();
/// 3DHEXASH: a hexagonal solid swinging off the screen's edges, its nearest faces shaded.
[[nodiscard]] std::unique_ptr <effect_base> make_depth_shaded_hexagon();
/// 3DHOLESH: the hexagonal solid open on two sides, over rings, every face filled.
[[nodiscard]] std::unique_ptr <effect_base> make_holed_hexagon();
/// 3DL4A: the letters L4A as flat polygons, turning and wandering.
[[nodiscard]] std::unique_ptr <effect_base> make_filled_letters();
/// 3D_13H: nine objects of filled polygons on Bas's units, M for the next.
[[nodiscard]] std::unique_ptr <effect_base> make_depth_shaded_objects();
/// 3D_LINE: two objects' edges, the faces turned away left out, M for the next.
[[nodiscard]] std::unique_ptr <effect_base> make_hidden_lines();
/// 3D_TMAP1, Jeroen Bouwens's: a cube's corners coloured by depth, blended across its faces.
[[nodiscard]] std::unique_ptr <effect_base> make_depth_gouraud_cube();
/// hiddenlinecube.cpp: a cube's edges, the faces turned away left out.
[[nodiscard]] std::unique_ptr <effect_base> make_hidden_line_cube();
/// flatcube.cpp: the cube's faces towards the viewer, each in a green of its own.
[[nodiscard]] std::unique_ptr <effect_base> make_flat_colored_cube();
/// flatshadedcube.cpp: the cube's faces towards the viewer, each as bright as the light on it.
[[nodiscard]] std::unique_ptr <effect_base> make_flat_shaded_cube();
/// gouraudcube.cpp: the cube's faces shaded smoothly from corner to corner.
[[nodiscard]] std::unique_ptr <effect_base> make_gouraud_shaded_cube();
/// phongcube.cpp: the cube shaded pixel by pixel, with a highlight.
[[nodiscard]] std::unique_ptr <effect_base> make_phong_shaded_cube();
/// DEMO1, X-Sharp's: a white ball shaded by an ambient light and three spotlights, the keys
/// switching them and moving it.
[[nodiscard]] std::unique_ptr <effect_base> make_spotlit_ball();

} // namespace demoscene
