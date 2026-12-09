//
// Created by igor on 09/12/2026.
//

#pragma once

/**
 * @file draw_curves.hh
 * @brief Curves as points: quadratic and cubic Bézier, centripetal Catmull-Rom, arc and ellipse
 *        (painter.md §2.17, render_model.md R58).
 *
 * Each function returns the points of a polyline that strays no further than @p tolerance pixels
 * from the true curve: draw it with draw_polyline() or fill it with fill_polygon(). They draw
 * nothing and need no scene. The points are in the space of the points given, so a curve through
 * pixels draws through those pixels.
 *
 * Angles are degrees clockwise from +x on screen, as rotations are. A curve so large that it would
 * need more than 65 536 pieces to meet the tolerance comes out coarser, so the point count stays
 * bounded; that takes a radius around 10^8 pixels at the default tolerance.
 *
 * Every function fails ENFORCE on a point or angle that is not finite, a tolerance that is not
 * positive and finite, or a radius that is negative or not finite.
 */

#include <neutrino/coordinates.hh>
#include <neutrino/neutrino_export.h>
#include <neutrino/video/painter/draw_lines.hh>

#include <span>
#include <vector>

namespace neutrino {
    /// @brief The curves' default tolerance, in pixels.
    inline constexpr float curve_tolerance = 0.25f;

    /// @brief The quadratic Bézier curve from @p p0 to @p p1 pulled towards @p c; both ends
    ///        included.
    NEUTRINO_EXPORT [[nodiscard]] std::vector <render_pos> quadratic_bezier(render_pos p0, render_pos c, render_pos p1,
                                                                           float tolerance = curve_tolerance);

    /// @brief The cubic Bézier curve from @p p0 to @p p1 with control points @p c0 and @p c1;
    ///        both ends included.
    NEUTRINO_EXPORT [[nodiscard]] std::vector <render_pos> cubic_bezier(render_pos p0, render_pos c0, render_pos c1,
                                                                       render_pos p1,
                                                                       float tolerance = curve_tolerance);

    /**
     * @brief The centripetal Catmull-Rom spline through @p through.
     *
     * It passes through every point, and close points make no cusps or loops. Points repeated in
     * a row count once. Open, each end piece leaves straight towards the next point. Closed, it
     * joins the last point to the first, and the first is not repeated: draw it closed. Fewer
     * than two distinct points come back as they are.
     */
    NEUTRINO_EXPORT [[nodiscard]] std::vector <render_pos> catmull_rom(std::span <const render_pos> through,
                                                                      closed shape = closed::no,
                                                                      float tolerance = curve_tolerance);

    /// @brief The arc of the circle round @p centre from @p from_degrees to @p to_degrees,
    ///        clockwise when @p to_degrees is the larger; both ends included. A sweep past a
    ///        whole turn goes over itself.
    NEUTRINO_EXPORT [[nodiscard]] std::vector <render_pos> arc(render_pos centre, float radius, float from_degrees,
                                                              float to_degrees, float tolerance = curve_tolerance);

    /// @brief The ellipse round @p centre with radii @p rx and @p ry, from its rightmost point
    ///        clockwise; closed, its first point not repeated. Always a simple polygon: one too
    ///        thin to keep three points -- a radius of zero, or one that rounds away at its
    ///        coordinates -- comes back as its long axis, two points, which fill nothing.
    NEUTRINO_EXPORT [[nodiscard]] std::vector <render_pos> ellipse(render_pos centre, float rx, float ry,
                                                                  float tolerance = curve_tolerance);
}
