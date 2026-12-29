#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The fractal card's effects, a source each, in the order the card shows them: Bas van
// Gaalen's Julia sets (1994), then Johan Gardhage's Mandelbrot set (retro-demoeffects).

/// FRACTAL3: a Julia set in real time, its orbit morphing, with zoom and pan.
[[nodiscard]] std::unique_ptr <effect_base> make_realtime_julia();
/// FRACZOOM: six pictures of a Julia set at closing windows, played back and forth as a zoom.
[[nodiscard]] std::unique_ptr <effect_base> make_julia_zoom();
/// mandelbrot.cpp: the Mandelbrot set, zooming ever faster into its edge.
[[nodiscard]] std::unique_ptr <effect_base> make_mandelbrot();

} // namespace demoscene
