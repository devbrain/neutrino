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

#include <array>
#include <optional>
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

    // A stroke @p width pixels wide with round ends: draw_line_thick's, and draw_arrow's and
    // draw_cross's thicker than a pixel.
    [[nodiscard]] inline line_params round_stroke(float width) noexcept {
        line_params p;
        p.width = width;
        p.ends = line_end::round;
        return p;
    }

    // The two ends of an arrow's head at @p to, coming from @p from: @p head_size long, each
    // @p head_angle degrees off the shaft, where the one-pixel arrow (sdlpp's) puts them. None
    // when the arrow has no length or no head (draw_lines.cc).
    [[nodiscard]] std::optional <std::array <render_pos, 2>> arrow_head(render_pos from, render_pos to, float head_size,
                                                                       float head_angle);

    // How a polyline's points are given: the pixels they name, whose centres it runs through
    // (draw_polyline()), or the render points it runs through, placed already (the world_pos
    // forms, draw_world.cc).
    enum class line_points : bool { named, centres };

    // draw_polyline() with the pattern @p style and the points as @p kind gives them, in @p c
    // where @p p has no gradient. ENFORCE: as draw_polyline() (draw_lines.cc). @p style is
    // not checked: its lengths are at least one pixel and its offset finite, as
    // set_line_style() makes the painter's and the world forms' zoom keeps them.
    void draw_polyline_with(std::span <const render_pos> points, const line_params& p, closed shape, const color& c,
                            const line_style& style, line_points kind);

    // ENFORCE: @p p can be drawn, whatever the points: draw_polyline()'s check (draw_lines.cc).
    void check_line_params(const line_params& p);
}
