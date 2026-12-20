//
// Created by igor on 09/12/2026.
//

#pragma once

/**
 * @file draw_lines.hh
 * @brief Wide lines: polylines and rectangles of any width, with colour gradients across and
 *        along them, chosen ends and corners (painter.md §2.17, render_model.md R58).
 *
 * The contract of primitives.hh applies: render-space coordinates, the pixel_snap policy,
 * draw-failure counting, and the current scene's painter state (its blend, clip, target and
 * line style). How a line is drawn is a line_params value passed with each call, as
 * quad_params is to draw_picture(); the pattern (solid, dashed, dotted) is the scene's
 * line_style.
 *
 * Points name pixels, as in draw_line(): the point (x, y) is the pixel whose top-left corner
 * it is, and the centre line runs through pixel centres. A line covers the pixels its points
 * name -- a width-1 horizontal or vertical line covers what draw_line() covers -- and its ends
 * are added beyond them. Under pixel_snap::logical the points are rounded first.
 *
 * Where the line turns, its pieces meet without overlapping, so a translucent line is blended
 * once at every corner; only where it crosses itself, or turns sharply on a segment shorter
 * than it is wide, are pixels blended twice.
 */

#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/color.hh>
#include <neutrino/neutrino_export.h>

#include <concepts>
#include <cstdint>
#include <span>
#include <vector>

namespace neutrino {
    /// @brief The ends of an open line and of every dash.
    enum class line_end : std::uint8_t {
        flat,     ///< at the end pixels' outer edges
        extended, ///< square, half the width past the end points (a width-1 line: as flat)
        round     ///< a half disc of half the width around each end point
    };

    /// @brief How a polyline turns at its points.
    enum class line_corner : std::uint8_t {
        sharp, ///< the edges meet in a point; narrower than line_params::cut_angle, cut
        cut,   ///< the point is cut off flat; a U-turn at the turn pixel's outer edge, so it
               ///< covers that pixel as a flat end does (a sharp U-turn too)
        round  ///< rounded
    };

    /**
     * @brief How a line is drawn: its width, its colours, its ends and corners.
     *
     * Both gradients are colours spread evenly and interpolated between; one colour is a solid
     * line, and a colour given more than once holds over more of it: {red, red, red, clear}
     * fades only in the last third. Given both, they multiply per channel; given neither, the
     * line has the draw colour.
     */
    struct line_params {
        /// Pixels across; positive.
        float width{1.0f};
        /// From the left edge to the right edge, as seen walking from the first point to the
        /// last on screen.
        std::vector <color> width_gradient{};
        /// Over the whole length, from the first pixel to the last; a closed polyline's comes
        /// back round to its first point.
        std::vector <color> length_gradient{};
        line_end ends{line_end::flat};
        line_corner corners{line_corner::sharp};
        /// Degrees, 0..180: a sharp corner narrower than this is drawn cut, so narrow angles
        /// make no long spikes. The default is SVG's miter limit of 4.
        float cut_angle{29.0f};
    };

    /// @brief Whether a polyline goes back from its last point to its first.
    enum class closed : bool { no, yes };

    /**
     * @brief Draw a line from pixel @p a to pixel @p b.
     *
     * Equal points draw nothing.
     * @throws when @p p's width is not positive and finite, its cut_angle is not within 0..180,
     *         or its ends or corners are not one of the enumerators.
     */
    NEUTRINO_EXPORT void draw_line(const point& a, const point& b, const line_params& p);

    /**
     * @brief Draw a polyline through @p points; @p shape says whether it goes back to the first.
     *
     * Points in a row closer than a thousandth of a pixel count once; fewer than two distinct
     * points draw nothing. The whole polyline, dashes included, is one draw.
     * @throws as draw_line(), and when a point is not finite.
     */
    NEUTRINO_EXPORT void draw_polyline(std::span <const point> points, const line_params& p,
                                       closed shape = closed::no);
    /// @brief draw_polyline() through render positions: the centre line runs through
    ///        (x + 0.5, y + 0.5), each rounded first under pixel_snap::logical.
    NEUTRINO_EXPORT void draw_polyline(std::span <const render_pos> points, const line_params& p,
                                       closed shape = closed::no);

    /**
     * @brief Draw the border of @p r with @p p: through the pixels draw_rect(r) draws, closed and
     *        clockwise from its top-left, so a width_gradient runs from the outside in. A wider
     *        line grows to both sides.
     *
     * A rectangle one pixel wide or high is the line along it, with flat ends; one with no
     * area, or of a single pixel, draws nothing.
     * @throws as draw_line().
     */
    NEUTRINO_EXPORT void draw_rect(const rect& r, const line_params& p);

    /**
     * @brief Fill the polygon with corners @p points, in the draw colour.
     *
     * A fill is continuous, as draw_geometry() is: a point is a position, not a pixel, and the
     * pixels whose centres lie inside are drawn, so a rectangle's corners fill what
     * draw_rect_fill() fills. Either winding. Points in a row closer than a thousandth of a pixel
     * count once, as does a last point that close to the first. A convex polygon is drawn as a
     * fan, any other cut by ear clipping; fewer than three points, or all on one line, draw
     * nothing. The polygon is checked and cut as given; under pixel_snap::logical the corners of
     * the triangles are then rounded, as draw_geometry() rounds its vertices, so rounding never
     * fails a polygon -- where it folds a sliver over, a few pixels can be blended twice. One
     * draw. Gradients and textures are draw_geometry()'s.
     * @throws when a point is not finite, or when the polygon is not simple: an edge crosses or
     *         touches another. The edges are checked at every call, O(n^2) in the corners; a
     *         convex polygon skips the check.
     */
    NEUTRINO_EXPORT void fill_polygon(std::span <const render_pos> points);
    /// @brief fill_polygon() in colour @p c.
    NEUTRINO_EXPORT void fill_polygon(std::span <const render_pos> points, const color& c);
    /// @brief fill_polygon() with whole-pixel corners.
    NEUTRINO_EXPORT void fill_polygon(std::span <const point> points);
    /// @brief fill_polygon() with whole-pixel corners, in colour @p c.
    NEUTRINO_EXPORT void fill_polygon(std::span <const point> points, const color& c);

    namespace detail {
        NEUTRINO_EXPORT void draw_line(render_pos a, render_pos b, const line_params& p);
    }

    /// @brief draw_line() between render positions, as draw_polyline() takes them.
    ///        A template, as in primitives.hh, so a braced `{x, y}` keeps selecting the point form.
    template<std::same_as <render_pos> P>
    void draw_line(P a, P b, const line_params& p) { detail::draw_line(a, b, p); }

    // ---- world-space forms (painter.md §2.20; the rules in primitives.hh) ----------------------
    // Through the current scene's camera, the line running through the centres of the world
    // pixels named; @c line_params::width is in world pixels, times the zoom and at least one
    // render pixel, and so are the line style's lengths. Flat ends reach the outer edges of the
    // end world pixels. ENFORCE: a camera (set_camera()); as their render forms.

    namespace detail {
        NEUTRINO_EXPORT void draw_line(world_pos a, world_pos b, const line_params& p);
        NEUTRINO_EXPORT void draw_rect(const world_bounds& b, const line_params& p);
    }

    /// @brief draw_line() between world positions, through the camera.
    template<std::same_as <world_pos> P>
    void draw_line(P a, P b, const line_params& p) { detail::draw_line(a, b, p); }

    /// @brief draw_polyline() through world positions, through the camera.
    NEUTRINO_EXPORT void draw_polyline(std::span <const world_pos> points, const line_params& p,
                                       closed shape = closed::no);

    /// @brief Draw the border of the world area @p b with @p p, through the camera: along its
    ///        border world pixels, as draw_rect(const rect&, const line_params&) goes along the
    ///        border pixels of its rectangle.
    template<std::same_as <world_bounds> B>
    void draw_rect(const B& b, const line_params& p) { detail::draw_rect(b, p); }

    /// @brief fill_polygon() with corners at world positions, through the camera: an area's
    ///        corners, where they land, as draw_rect_fill() at world bounds fills.
    NEUTRINO_EXPORT void fill_polygon(std::span <const world_pos> points);
    /// @brief fill_polygon() at world positions, in colour @p c.
    NEUTRINO_EXPORT void fill_polygon(std::span <const world_pos> points, const color& c);
}
