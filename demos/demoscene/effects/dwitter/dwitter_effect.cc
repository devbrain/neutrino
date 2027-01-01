#include "dwitters.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 58,
    .name = "Dwitter One-Liners",
    .summary = "27 demos of 140 characters at most",
    .original_file = "dwitter (oldskewlish), after 27 dweets of dwitter.net",
    .author = "Pierre-Jean Turpeau, after smtsjhr, katkip, Renaud___, icecuber, cantelope, lionleaf, recursive "
              "and others",
    .math_formula = "u(t): at most 140 characters of JavaScript a frame, through fillRect on a canvas scaled to 320 "
                    "wide",
    .description = "Size-coding: 27 dweets, each a demo of at most 140 characters from dwitter.net, in Pierre-Jean "
                   "Turpeau's C, drawn through a fillRect on a canvas scaled to the screen.",
    .controls_hint = "Space: Next Dweet",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_swaying_grid, make_waving_field, make_hyperbola_moire, make_corner_rings, make_splashing_drops,
            make_turning_rectangles, make_spiral_sphere, make_wobbling_lissajous, make_pulsing_squares,
            make_swinging_snake, make_ribbed_ring, make_pong, make_turning_spiral, make_pole_wound_sphere,
            make_two_metaballs, make_sheared_wave_surface, make_writhing_curve, make_breathing_rectangles,
            make_hopping_stairs, make_rolling_hills, make_dot_cube, make_curling_line, make_rippling_dot_grid,
            make_rolling_waves, make_fireworks, make_dot_cylinder, make_hill_flight});
    }}};
} // namespace

} // namespace demoscene
