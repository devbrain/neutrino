//
// Created by igor on 27/12/2026.
//

#pragma once

// The corners of a polygon to fill, checked as fill_polygon checks them: the painter's fill and
// the CPU canvas's take the same polygons. Internal.

#include <neutrino/coordinates.hh>
#include <euler/coordinates/point2.hh>

#include <span>

namespace neutrino::detail::drawing {
    // The corners of the polygon @p points to fill as given: points in a row closer than
    // line_same_point once, and a last point that close to the first dropped. Empty when it
    // fills nothing: fewer than three corners, or all on one line. Rebuilt at each call in a
    // scratch buffer that keeps its capacity, so valid until the next call.
    // ENFORCE: every point is finite, and the polygon is simple: no edge crosses or touches
    // another.
    [[nodiscard]] std::span <const euler::point2f> polygon_to_fill(std::span <const render_pos> points);
}
