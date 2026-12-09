//
// Created by igor on 09/12/2026.
//

#pragma once

// The triangles of a wide line (painter.md §2.17, R58): its pieces of strips across the width,
// its corners, ends, dashes and dots. Pure geometry, no renderer. Internal.

#include <neutrino/coordinates.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/line_style.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <sdlpp/video/vertex.hh>

#include <span>
#include <vector>

namespace neutrino::detail::drawing {
    // Triangles as SDL takes them: positions in render space, colours straight.
    struct line_mesh {
        std::vector <sdlpp::vertex> vertices;
        std::vector <int> indices;
    };

    // Round ends, corners and dots are flattened to within this many pixels, the curves'
    // default tolerance.
    inline constexpr float line_tolerance = 0.25f;

    // Points of a line closer than this, in pixels, are one point: a shorter segment has no
    // direction to speak of.
    inline constexpr float line_same_point = 1e-3f;

    // Appends to @p out the triangles of the polyline through the pixel centres @p centres,
    // drawn with @p p and the pattern @p style; @p base is its colour when @p p has no gradient.
    // @p centres are in render space, at least two of them, no two in a row closer than
    // line_same_point; a closed polyline's last point is not its first again. The lengths
    // @p style's pattern uses are finite and at least one pixel. Checks nothing: the caller has.
    //
    // No two triangles in a row share two corners, so SDL's software renderer never takes
    // them for a rectangle (SDL_SW_RenderGeometryRaw), which it would fill with blend `blend`
    // whatever the painter's blend, leaving that blend for the rest of the call.
    //
    // Where the line turns, its pieces meet on the corner's bisector or around it without
    // overlapping; a corner whose bisector would reach back past half a segment (a sharp turn
    // on a short segment) lets its inner side overlap instead.
    // Appends the triangle @p a @p b @p c, indices into @p out's vertices, sharing at most one
    // corner with the triangle before it: the others it shares are copied. SDL's software
    // renderer fills two triangles in a row that share two corners and make a one-colour
    // axis-aligned rectangle as a rect, cut to whole pixels and blended with `blend` whatever
    // the painter's blend, and leaves that blend for the rest of the call
    // (SDL_SW_RenderGeometryRaw). It tells shared corners by their indices; given no indices, it
    // takes equal vertices for shared ones, so only an indexed draw escapes it.
    void append_triangle(line_mesh& out, int a, int b, int c);

    void build_line(line_mesh& out, std::span <const render_pos> centres, closed shape, const line_params& p,
                    const line_style& style, const color& base);

    // draw_line(a, b, p) in @p c where @p p has no gradient: draw_line_thick's forms that are
    // given a colour (draw_lines.cc).
    void draw_thick_line(render_pos a, render_pos b, const line_params& p, const color& c);
}
