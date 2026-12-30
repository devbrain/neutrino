#pragma once

#include "../geometry/sine_table.hh"

#include <euler/coordinates/point2.hh>

/**
 * The own effects' Lissajous paths: a point whose coordinates each swing on a wave of their own.
 */
namespace demoscene {

/// One coordinate of a Lissajous path: centre + amplitude · wave(rate · t + phase).
struct orbit_axis {
    float centre = 0.0f;
    float amplitude = 0.0f;
    float rate = 1.0f;         ///< radians for each unit of t
    float phase = 0.0f;        ///< radians added to rate · t
    wave shape = wave::sine;   ///< the sine or the cosine itself, not a sine shifted by π/2
};

/// A point's path: x and y each on their own axis.
struct orbit_params {
    orbit_axis x;
    orbit_axis y;
};

/// @p axis's coordinate at @p t.
[[nodiscard]] float orbit(float t, const orbit_axis& axis) noexcept;
/// @p path's point at @p t.
[[nodiscard]] euler::point2 <float> orbit(float t, const orbit_params& path) noexcept;

} // namespace demoscene
