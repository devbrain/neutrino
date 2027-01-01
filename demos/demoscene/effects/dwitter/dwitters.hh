#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The dwitter card's dweets, a source each, in the order the sample's Space shows them.

/// u26 (d/11886 by katkip): a grid of squares rippling, columns and rows swaying in sines of the time.
[[nodiscard]] std::unique_ptr <effect_base> make_swaying_grid();
/// u00 (author not named): a field of squares in perspective, waving towards the viewer.
[[nodiscard]] std::unique_ptr <effect_base> make_waving_field();
/// u01 (d/15798 by smtsjhr): a moiré of hyperbolas, a sine of the product of the distances from the middle.
[[nodiscard]] std::unique_ptr <effect_base> make_hyperbola_moire();
/// u02 (d/9427 by katkip): a grid of cells whose colours ring round the corner as the time goes on.
[[nodiscard]] std::unique_ptr <effect_base> make_corner_rings();
/// u03 (d/1494 by Renaud___): drops falling and splashing into rings as they land.
[[nodiscard]] std::unique_ptr <effect_base> make_splashing_drops();
/// u04 (by smtsjhr): a grid of rectangles, each turning at its own speed.
[[nodiscard]] std::unique_ptr <effect_base> make_turning_rectangles();
/// u05 (author not named): a ball of dots wound round a sphere in a spiral, turning.
[[nodiscard]] std::unique_ptr <effect_base> make_spiral_sphere();
/// u06 (by katkip): three wobbling Lissajous figures of strokes round the middle.
[[nodiscard]] std::unique_ptr <effect_base> make_wobbling_lissajous();
/// u07 (author not named): a grid of squares pulsing out from the middle in rings.
[[nodiscard]] std::unique_ptr <effect_base> make_pulsing_squares();
/// u08 (author not named): a chain of squares swinging as a snake.
[[nodiscard]] std::unique_ptr <effect_base> make_swinging_snake();
/// u09 (author not named): a ribbed ring of dots turning in perspective.
[[nodiscard]] std::unique_ptr <effect_base> make_ribbed_ring();
/// u10 (d/135 by icecuber): Pong: a ball bouncing between two paddles that follow it.
[[nodiscard]] std::unique_ptr <effect_base> make_pong();
/// u11 (author not named): squares on a spiral seen in perspective, turning.
[[nodiscard]] std::unique_ptr <effect_base> make_turning_spiral();
/// u12 (author not named): a sphere of dots wound from pole to pole, turning.
[[nodiscard]] std::unique_ptr <effect_base> make_pole_wound_sphere();
/// u13 (author not named): two metaballs, one sliding through the other.
[[nodiscard]] std::unique_ptr <effect_base> make_two_metaballs();
/// u14 (author not named): a wave surface seen from the side, sheared as it moves.
[[nodiscard]] std::unique_ptr <effect_base> make_sheared_wave_surface();
/// u15 (author not named): a curve of dots writhing in folded sines.
[[nodiscard]] std::unique_ptr <effect_base> make_writhing_curve();
/// uu16 (author not named): a grid of rectangles growing and shrinking at their own speeds.
[[nodiscard]] std::unique_ptr <effect_base> make_breathing_rectangles();
/// u17 (author not named): a staircase scrolling down, a square hopping on it.
[[nodiscard]] std::unique_ptr <effect_base> make_hopping_stairs();
/// u18 (d/113 by icecuber): hills rolling past in perspective, the nearer larger and lighter.
[[nodiscard]] std::unique_ptr <effect_base> make_rolling_hills();
/// u19 (author not named): a cube of dots turning, each sized by its depth.
[[nodiscard]] std::unique_ptr <effect_base> make_dot_cube();
/// u20 (author not named): a line of squares curling and uncurling.
[[nodiscard]] std::unique_ptr <effect_base> make_curling_line();
/// u21 (author not named): a grid of dots seen at an angle, rippling in rings round its middle.
[[nodiscard]] std::unique_ptr <effect_base> make_rippling_dot_grid();
/// u22 (d/2556 by cantelope): waves rolling towards the viewer in perspective.
[[nodiscard]] std::unique_ptr <effect_base> make_rolling_waves();
/// u23 (d/193 by lionleaf): fireworks: a rocket rising and bursting into sparks.
[[nodiscard]] std::unique_ptr <effect_base> make_fireworks();
/// u24 (d/7275 by lionleaf): a cylinder of dots turning in perspective.
[[nodiscard]] std::unique_ptr <effect_base> make_dot_cylinder();
/// u25 (d/1978 by recursive): a flight over hills of cosines, row after row in perspective.
[[nodiscard]] std::unique_ptr <effect_base> make_hill_flight();

} // namespace demoscene
