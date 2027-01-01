#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The Lissajous card's effects, a source each, in the order the card shows them: the gallery's
// own after Bas van Gaalen's FADEPLOT, Bas van Gaalen's (1994), Johan Gardhage's
// (retro-demoeffects), then Pierre-Jean Turpeau's (oldskewlish).

/// The gallery's own, after FADEPLOT: 3D curves and knots of dots over a fading screen.
[[nodiscard]] std::unique_ptr <effect_base> make_phosphor_lissajous();
/// PLOT: a chain of dots on four sines, ten shades of it a retrace.
[[nodiscard]] std::unique_ptr <effect_base> make_dot_chain();
/// DOTS3: a random figure of striped dots on a sine table.
[[nodiscard]] std::unique_ptr <effect_base> make_dot_figures();
/// linedance2.cpp: 360 dots on a curve of three sines, turning a degree a frame.
[[nodiscard]] std::unique_ptr <effect_base> make_sine_curve();
/// lissajou: seven 3D knots of additive splats leaving phosphor trails.
[[nodiscard]] std::unique_ptr <effect_base> make_knot_splats();

} // namespace demoscene
