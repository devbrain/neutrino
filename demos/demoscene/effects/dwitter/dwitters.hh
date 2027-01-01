#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The dwitter card's dweets, a source each, in the order the sample's Space shows them.

/// u26 (d/11886 by katkip): a grid of squares rippling, columns and rows swaying in sines of the time.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u26();
/// u00 (author not named): a field of squares in perspective, waving towards the viewer.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u00();
/// u01 (d/15798 by smtsjhr): a moiré of hyperbolas, a sine of the product of the distances from the middle.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u01();
/// u02 (d/9427 by katkip): a grid of cells whose colours ring round the corner as the time goes on.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u02();
/// u03 (d/1494 by Renaud___): drops falling and splashing into rings as they land.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u03();
/// u04 (by smtsjhr): a grid of rectangles, each turning at its own speed.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u04();
/// u05 (author not named): a ball of dots wound round a sphere in a spiral, turning.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u05();
/// u06 (by katkip): three wobbling Lissajous figures of strokes round the middle.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u06();
/// u07 (author not named): a grid of squares pulsing out from the middle in rings.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u07();
/// u08 (author not named): a chain of squares swinging as a snake.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u08();
/// u09 (author not named): a ribbed ring of dots turning in perspective.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u09();
/// u10 (d/135 by icecuber): Pong: a ball bouncing between two paddles that follow it.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u10();
/// u11 (author not named): squares on a spiral seen in perspective, turning.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u11();
/// u12 (author not named): a sphere of dots wound from pole to pole, turning.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u12();
/// u13 (author not named): two metaballs, one sliding through the other.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u13();
/// u14 (author not named): a wave surface seen from the side, sheared as it moves.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u14();
/// u15 (author not named): a curve of dots writhing in folded sines.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u15();
/// uu16 (author not named): a grid of rectangles growing and shrinking at their own speeds.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_uu16();
/// u17 (author not named): a staircase scrolling down, a square hopping on it.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u17();
/// u18 (d/113 by icecuber): hills rolling past in perspective, the nearer larger and lighter.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u18();
/// u19 (author not named): a cube of dots turning, each sized by its depth.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u19();
/// u20 (author not named): a line of squares curling and uncurling.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u20();
/// u21 (author not named): a grid of dots seen at an angle, rippling in rings round its middle.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u21();
/// u22 (d/2556 by cantelope): waves rolling towards the viewer in perspective.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u22();
/// u23 (d/193 by lionleaf): fireworks: a rocket rising and bursting into sparks.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u23();
/// u24 (d/7275 by lionleaf): a cylinder of dots turning in perspective.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u24();
/// u25 (d/1978 by recursive): a flight over hills of cosines, row after row in perspective.
[[nodiscard]] std::unique_ptr <effect_base> make_dweet_u25();

} // namespace demoscene
