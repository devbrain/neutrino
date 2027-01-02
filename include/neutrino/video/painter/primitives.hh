//
// Created by igor on 03/07/2026.
//

#pragma once

/**
 * @file primitives.hh
 * @brief Immediate-mode 2D primitives on the bound target: points, lines, rectangles,
 *        circles, triangles, arrows and crosses.
 *
 * Free functions that draw in call order on the bound target -- the GPU renderer, or a
 * canvas inside WITH_TARGET(canvas) -- with no retained scene and no batching. Coordinates
 * are render-space pixels: integer @c point / @c rect
 * overloads, and float @c render_pos / @c render_rect overloads (see the section at the
 * end). Both reach SDL3 as floats; the pixel_snap policy (device.hh) decides whether
 * fractions are rounded to whole logical pixels first. Textures, atlas pictures and sprites
 * have their own headers (draw_texture.hh, draw_picture.hh, sprite/draw_sprite.hh) under the
 * same contract.
 *
 * Drawing is fire-and-forget: draw and set functions return @c void. Mistakes in the arguments (a
 * non-finite or non-positive scale, a non-finite rotation) throw. A failure inside SDL itself (a
 * lost renderer, out of memory while queuing) can't be handled per call, so it is logged --
 * rate-limited per call site -- and counted in
 * @ref neutrino::draw_failure_count() "draw_failure_count()". Getters return the value directly.
 * Per-function briefs below do not restate this and instead describe *what* is drawn and what the
 * parameters mean.
 *
 * Every draw call reads the current scene's painter state (painter_state.hh) and sets
 * the SDL state it uses from it at the call: state set straight on the renderer does not
 * reach it. With no scene current a draw fails ENFORCE. Overloads that take no
 * @c color draw with the state's draw colour; overloads that take a trailing @c color draw
 * with that colour for the single call, and the state does not change.
 */

#include <neutrino/geometry_types.hh>
#include <neutrino/video/color.hh>
#include <neutrino/neutrino_export.h>

#include <concepts>

namespace neutrino {
    /// @brief Draw a single pixel at (@p x, @p y) in the current draw colour.
    NEUTRINO_EXPORT void draw_point(int x, int y);
    /// @brief Draw a single pixel at (@p x, @p y) in colour @p c.
    NEUTRINO_EXPORT void draw_point(int x, int y, const color& c);
    /// @brief Draw a single pixel at point @p p in the current draw colour.
    NEUTRINO_EXPORT void draw_point(const point& p);
    /// @brief Draw a single pixel at point @p p in colour @p c.
    NEUTRINO_EXPORT void draw_point(const point& p, const color& c);

    /// @brief Draw a line from (@p x1, @p y1) to (@p x2, @p y2) in the current draw colour.
    NEUTRINO_EXPORT void draw_line(int x1, int y1, int x2, int y2);
    /// @brief Draw a line from (@p x1, @p y1) to (@p x2, @p y2) in colour @p c.
    NEUTRINO_EXPORT void draw_line(int x1, int y1, int x2, int y2, const color& c);
    /// @brief Draw a line between points @p p1 and @p p2 in the current draw colour.
    NEUTRINO_EXPORT void draw_line(const point& p1, const point& p2);
    /// @brief Draw a line between points @p p1 and @p p2 in colour @p c.
    NEUTRINO_EXPORT void draw_line(const point& p1, const point& p2, const color& c);
    /// @brief Draw line segment @p l (its endpoints) in the current draw colour.
    NEUTRINO_EXPORT void draw_line(const line& l);
    /// @brief Draw line segment @p l (its endpoints) in colour @p c.
    NEUTRINO_EXPORT void draw_line(const line& l, const color& c);

    /// @brief Draw the outline of the rectangle between the corners (@p x1,@p y1) and
    ///        (@p x2,@p y2), in either order, in the current draw colour. Its columns run from
    ///        the smaller x up to the larger and its rows from the smaller y up to the larger, the
    ///        larger's own left out, as a rect's are; equal corners draw nothing.
    NEUTRINO_EXPORT void draw_rect(int x1, int y1, int x2, int y2);
    /// @brief Draw the outline of the rectangle between corners (@p x1,@p y1) and (@p x2,@p y2), as
    ///        draw_rect(int, int, int, int) does, in colour @p c.
    NEUTRINO_EXPORT void draw_rect(int x1, int y1, int x2, int y2, const color& c);
    /// @brief Draw the outline of rectangle @p r (x, y, w, h) in the current draw colour: the
    ///        border of the pixels draw_rect_fill() fills, each pixel once; nothing when that
    ///        fill is empty. A negative size reaches left or up, as the fill's does.
    NEUTRINO_EXPORT void draw_rect(const rect& r);
    /// @brief Draw the outline of rectangle @p r (x, y, w, h) in colour @p c.
    NEUTRINO_EXPORT void draw_rect(const rect& r, const color& c);

    /// @brief Fill the rectangle between the corners (@p x1,@p y1) and (@p x2,@p y2), in either
    ///        order, in the current draw colour: the pixels draw_rect(int, int, int, int) outlines
    ///        and those inside it; equal corners fill nothing.
    NEUTRINO_EXPORT void draw_rect_fill(int x1, int y1, int x2, int y2);
    /// @brief Fill the rectangle between corners (@p x1,@p y1) and (@p x2,@p y2), as
    ///        draw_rect_fill(int, int, int, int) does, in colour @p c.
    NEUTRINO_EXPORT void draw_rect_fill(int x1, int y1, int x2, int y2, const color& c);
    /// @brief Draw filled rectangle @p r (x, y, w, h) in the current draw colour.
    NEUTRINO_EXPORT void draw_rect_fill(const rect& r);
    /// @brief Draw filled rectangle @p r (x, y, w, h) in colour @p c.
    NEUTRINO_EXPORT void draw_rect_fill(const rect& r, const color& c);

    /// @brief Draw an anti-aliased line from (@p x1,@p y1) to (@p x2,@p y2) in the current draw colour.
    NEUTRINO_EXPORT void draw_line_aa(int x1, int y1, int x2, int y2);
    /// @brief Draw an anti-aliased line from (@p x1,@p y1) to (@p x2,@p y2) in colour @p c.
    NEUTRINO_EXPORT void draw_line_aa(int x1, int y1, int x2, int y2, const color& c);
    /// @brief Draw an anti-aliased line between points @p p1 and @p p2 in the current draw colour.
    NEUTRINO_EXPORT void draw_line_aa(const point& p1, const point& p2);
    /// @brief Draw an anti-aliased line between points @p p1 and @p p2 in colour @p c.
    NEUTRINO_EXPORT void draw_line_aa(const point& p1, const point& p2, const color& c);
    /// @brief Draw anti-aliased line segment @p l in the current draw colour.
    NEUTRINO_EXPORT void draw_line_aa(const line& l);
    /// @brief Draw anti-aliased line segment @p l in colour @p c.
    NEUTRINO_EXPORT void draw_line_aa(const line& l, const color& c);

    /// @brief Draw a line from (@p x1,@p y1) to (@p x2,@p y2) with stroke width @p w
    ///        pixels, in the current draw colour.
    NEUTRINO_EXPORT void draw_line_thick(int x1, int y1, int x2, int y2, float w);
    /// @brief Draw a line of width @p w pixels between (@p x1,@p y1) and (@p x2,@p y2) in colour @p c.
    NEUTRINO_EXPORT void draw_line_thick(int x1, int y1, int x2, int y2, float w, const color& c);
    /// @brief Draw a line of width @p w pixels between points @p p1 and @p p2 in the current draw colour.
    NEUTRINO_EXPORT void draw_line_thick(const point& p1, const point& p2, float w);
    /// @brief Draw a line of width @p w pixels between points @p p1 and @p p2 in colour @p c.
    NEUTRINO_EXPORT void draw_line_thick(const point& p1, const point& p2, float w, const color& c);
    /// @brief Draw line segment @p l with stroke width @p w pixels in the current draw colour.
    NEUTRINO_EXPORT void draw_line_thick(const line& l, float w);
    /// @brief Draw line segment @p l with stroke width @p w pixels in colour @p c.
    NEUTRINO_EXPORT void draw_line_thick(const line& l, float w, const color& c);

    /// @brief Draw a dashed line from @p p1 to @p p2: @p dash-pixel marks separated by
    ///        @p gap-pixel gaps, in the current draw colour. When @p dash + @p gap is under one
    ///        pixel, or a length is not finite, it makes no pattern and the line is drawn solid;
    ///        so are the other dashed overloads.
    NEUTRINO_EXPORT void draw_line_dashed(const point& p1, const point& p2, int dash, int gap);
    /// @brief Draw a dashed line from @p p1 to @p p2 (@p dash-px marks, @p gap-px gaps) in colour @p c.
    NEUTRINO_EXPORT void draw_line_dashed(const point& p1, const point& p2, int dash, int gap, const color& c);
    /// @brief Draw dashed line segment @p l (@p dash-px marks, @p gap-px gaps) in the current draw colour.
    NEUTRINO_EXPORT void draw_line_dashed(const line& l, int dash, int gap);
    /// @brief Draw dashed line segment @p l (@p dash-px marks, @p gap-px gaps) in colour @p c.
    NEUTRINO_EXPORT void draw_line_dashed(const line& l, int dash, int gap, const color& c);

    /// @brief Draw a dotted line from @p p1 to @p p2 with dots every @p spacing pixels,
    ///        in the current draw colour. A @p spacing under one pixel, or not finite, makes no
    ///        pattern and the line is drawn solid; so are the other dotted overloads.
    NEUTRINO_EXPORT void draw_line_dotted(const point& p1, const point& p2, int spacing);
    /// @brief Draw a dotted line from @p p1 to @p p2 with dots every @p spacing pixels, in colour @p c.
    NEUTRINO_EXPORT void draw_line_dotted(const point& p1, const point& p2, int spacing, const color& c);
    /// @brief Draw dotted line segment @p l with dots every @p spacing pixels in the current draw colour.
    NEUTRINO_EXPORT void draw_line_dotted(const line& l, int spacing);
    /// @brief Draw dotted line segment @p l with dots every @p spacing pixels in colour @p c.
    NEUTRINO_EXPORT void draw_line_dotted(const line& l, int spacing, const color& c);

    /// @brief Draw a circle outline centred at (@p x1,@p y1) with the given @p radius,
    ///        in the current draw colour.
    NEUTRINO_EXPORT void draw_circle(int x1, int y1, int radius);
    /// @brief Draw a circle outline centred at (@p x1,@p y1) with the given @p radius, in colour @p c.
    NEUTRINO_EXPORT void draw_circle(int x1, int y1, int radius, const color& c);
    /// @brief Draw the outline of circle @p c (centre and radius) in the current draw colour.
    NEUTRINO_EXPORT void draw_circle(const circle& c);
    /// @brief Draw the outline of circle @p shape in colour @p c.
    NEUTRINO_EXPORT void draw_circle(const circle& shape, const color& c);

    /// @brief Draw a filled disc centred at (@p x1,@p y1) with the given @p radius,
    ///        in the current draw colour.
    NEUTRINO_EXPORT void draw_circle_fill(int x1, int y1, int radius);
    /// @brief Draw a filled disc centred at (@p x1,@p y1) with the given @p radius, in colour @p c.
    NEUTRINO_EXPORT void draw_circle_fill(int x1, int y1, int radius, const color& c);
    /// @brief Draw filled disc @p c (centre and radius) in the current draw colour.
    NEUTRINO_EXPORT void draw_circle_fill(const circle& c);
    /// @brief Draw filled disc @p shape in colour @p c.
    NEUTRINO_EXPORT void draw_circle_fill(const circle& shape, const color& c);

    /// @brief Draw the outline of the triangle whose corners are the pixels @p p1, @p p2 and
    ///        @p p3, in the current draw colour: the pixels nearest the lines between them, each
    ///        drawn once, so a translucent colour blends evenly. Equal corners draw one pixel,
    ///        and corners on one line the line between the outer two.
    NEUTRINO_EXPORT void draw_triangle(const point& p1, const point& p2, const point& p3);
    /// @brief Draw the outline of the triangle with corner pixels @p p1, @p p2, @p p3 in colour @p c.
    NEUTRINO_EXPORT void draw_triangle(const point& p1, const point& p2, const point& p3, const color& c);
    /// @brief Draw the outline of the triangle with corner pixels (@p x1, @p y1), (@p x2, @p y2)
    ///        and (@p x3, @p y3) in the current draw colour.
    NEUTRINO_EXPORT void draw_triangle(int x1, int y1, int x2, int y2, int x3, int y3);
    /// @brief Draw the outline of the triangle with corner pixels (@p x1, @p y1), (@p x2, @p y2)
    ///        and (@p x3, @p y3) in colour @p c.
    NEUTRINO_EXPORT void draw_triangle(int x1, int y1, int x2, int y2, int x3, int y3, const color& c);

    /// @brief Fill the triangle whose corners are the pixels @p p1, @p p2 and @p p3, in the
    ///        current draw colour: the pixels draw_triangle() draws for them and all they
    ///        enclose, each drawn once.
    NEUTRINO_EXPORT void draw_triangle_fill(const point& p1, const point& p2, const point& p3);
    /// @brief Fill the triangle with corner pixels @p p1, @p p2, @p p3 in colour @p c.
    NEUTRINO_EXPORT void draw_triangle_fill(const point& p1, const point& p2, const point& p3, const color& c);
    /// @brief Fill the triangle with corner pixels (@p x1, @p y1), (@p x2, @p y2) and
    ///        (@p x3, @p y3) in the current draw colour.
    NEUTRINO_EXPORT void draw_triangle_fill(int x1, int y1, int x2, int y2, int x3, int y3);
    /// @brief Fill the triangle with corner pixels (@p x1, @p y1), (@p x2, @p y2) and
    ///        (@p x3, @p y3) in colour @p c.
    NEUTRINO_EXPORT void draw_triangle_fill(int x1, int y1, int x2, int y2, int x3, int y3, const color& c);

    /// @brief Draw an arrow from @p from to @p to in the current draw colour.
    ///        @p head_size is the arrowhead length in pixels, @p head_angle its
    ///        half-angle in degrees, @p thickness the stroke width in pixels.
    NEUTRINO_EXPORT void draw_arrow(const point& from, const point& to, int head_size = 8, float head_angle = 30.0f, float thickness = 1.0f);
    /// @brief Draw an arrow from @p from to @p to in colour @p c (@p head_size px head length,
    ///        @p head_angle deg half-angle; default thickness).
    NEUTRINO_EXPORT void draw_arrow(const point& from, const point& to, int head_size, float head_angle, const color& c);
    /// @brief Draw an arrow from @p from to @p to in colour @p c with an explicit @p thickness (px).
    NEUTRINO_EXPORT void draw_arrow(const point& from, const point& to, int head_size, float head_angle, float thickness, const color& c);
    /// @brief Draw an arrow along segment @p l (start -> end) in the current draw colour;
    ///        @p head_size / @p head_angle / @p thickness as above.
    NEUTRINO_EXPORT void draw_arrow(const line& l, int head_size = 8, float head_angle = 30.0f, float thickness = 1.0f);
    /// @brief Draw an arrow along segment @p l in colour @p c (default thickness).
    NEUTRINO_EXPORT void draw_arrow(const line& l, int head_size, float head_angle, const color& c);
    /// @brief Draw an arrow along segment @p l in colour @p c with an explicit @p thickness (px).
    NEUTRINO_EXPORT void draw_arrow(const line& l, int head_size, float head_angle, float thickness, const color& c);

    /// @brief Draw an X centred at @p center: two diagonals spanning a @p size × @p size
    ///        square, @p thickness pixels wide; current draw colour.
    NEUTRINO_EXPORT void draw_cross(const point& center, int size = 5, float thickness = 1.0f);
    /// @brief Draw an X centred at @p center, spanning @p size × @p size pixels, in colour @p c.
    NEUTRINO_EXPORT void draw_cross(const point& center, int size, const color& c);
    /// @brief Draw an X centred at @p center (spanning @p size × @p size px, stroke @p thickness px) in colour @p c.
    NEUTRINO_EXPORT void draw_cross(const point& center, int size, float thickness, const color& c);

    // ---- float render-space overloads -----------------------------------------------------------
    // The float forms are the real implementations; every integer overload above forwards to them.
    // Coordinates pass to SDL3 as floats unless the pixel_snap policy (device.hh) rounds them.
    //
    // Constrained TEMPLATES rather than plain overloads, as in device.hh: a braced `{x, y}`
    // initializes both `point` and `render_pos`, so a plain render_pos overload would make the
    // long-legal `draw_point({x, y})` ambiguous. A braced list is a non-deduced context, so these
    // templates are never candidates for it and `{x, y}` keeps selecting the integer overload.
    // Spell the float form `render_pos{x, y}` / `render_rect{x, y, w, h}`.

    namespace detail {
        NEUTRINO_EXPORT void draw_point(render_pos p);
        NEUTRINO_EXPORT void draw_point(render_pos p, const color& c);
        NEUTRINO_EXPORT void draw_line(render_pos a, render_pos b);
        NEUTRINO_EXPORT void draw_line(render_pos a, render_pos b, const color& c);
        NEUTRINO_EXPORT void draw_line_aa(render_pos a, render_pos b);
        NEUTRINO_EXPORT void draw_line_aa(render_pos a, render_pos b, const color& c);
        NEUTRINO_EXPORT void draw_line_thick(render_pos a, render_pos b, float w);
        NEUTRINO_EXPORT void draw_line_thick(render_pos a, render_pos b, float w, const color& c);
        NEUTRINO_EXPORT void draw_line_dashed(render_pos a, render_pos b, float dash, float gap);
        NEUTRINO_EXPORT void draw_line_dashed(render_pos a, render_pos b, float dash, float gap,
                                              const color& c);
        NEUTRINO_EXPORT void draw_line_dotted(render_pos a, render_pos b, float spacing);
        NEUTRINO_EXPORT void draw_line_dotted(render_pos a, render_pos b, float spacing, const color& c);
        NEUTRINO_EXPORT void draw_arrow(render_pos from, render_pos to, float head_size, float head_angle,
                                        float thickness);
        NEUTRINO_EXPORT void draw_arrow(render_pos from, render_pos to, float head_size, float head_angle,
                                        float thickness, const color& c);
        NEUTRINO_EXPORT void draw_cross(render_pos centre, float size, float thickness);
        NEUTRINO_EXPORT void draw_cross(render_pos centre, float size, float thickness, const color& c);
        NEUTRINO_EXPORT void draw_rect(const render_rect& r);
        NEUTRINO_EXPORT void draw_rect(const render_rect& r, const color& c);
        NEUTRINO_EXPORT void draw_rect_fill(const render_rect& r);
        NEUTRINO_EXPORT void draw_rect_fill(const render_rect& r, const color& c);
        NEUTRINO_EXPORT void draw_circle(render_pos centre, float radius);
        NEUTRINO_EXPORT void draw_circle(render_pos centre, float radius, const color& c);
        NEUTRINO_EXPORT void draw_circle_fill(render_pos centre, float radius);
        NEUTRINO_EXPORT void draw_circle_fill(render_pos centre, float radius, const color& c);
        NEUTRINO_EXPORT void draw_triangle(render_pos p1, render_pos p2, render_pos p3);
        NEUTRINO_EXPORT void draw_triangle(render_pos p1, render_pos p2, render_pos p3, const color& c);
        NEUTRINO_EXPORT void draw_triangle_fill(render_pos p1, render_pos p2, render_pos p3);
        NEUTRINO_EXPORT void draw_triangle_fill(render_pos p1, render_pos p2, render_pos p3, const color& c);
    }

    /// @brief Draw a single pixel at render position @p p in the current draw colour.
    template<std::same_as <render_pos> P>
    void draw_point(P p) { detail::draw_point(p); }
    /// @brief Draw a single pixel at render position @p p in colour @p c.
    template<std::same_as <render_pos> P>
    void draw_point(P p, const color& c) { detail::draw_point(p, c); }

    /// @brief Draw a line between render positions @p a and @p b in the current draw colour.
    template<std::same_as <render_pos> P>
    void draw_line(P a, P b) { detail::draw_line(a, b); }
    /// @brief Draw a line between render positions @p a and @p b in colour @p c.
    template<std::same_as <render_pos> P>
    void draw_line(P a, P b, const color& c) { detail::draw_line(a, b, c); }

    /// @brief Draw an anti-aliased line between render positions @p a and @p b in the current draw colour.
    template<std::same_as <render_pos> P>
    void draw_line_aa(P a, P b) { detail::draw_line_aa(a, b); }
    /// @brief Draw an anti-aliased line between render positions @p a and @p b in colour @p c.
    template<std::same_as <render_pos> P>
    void draw_line_aa(P a, P b, const color& c) { detail::draw_line_aa(a, b, c); }

    /// @brief Draw a line of width @p w between render positions @p a and @p b in the current draw colour.
    template<std::same_as <render_pos> P>
    void draw_line_thick(P a, P b, float w) { detail::draw_line_thick(a, b, w); }
    /// @brief Draw a line of width @p w between render positions @p a and @p b in colour @p c.
    template<std::same_as <render_pos> P>
    void draw_line_thick(P a, P b, float w, const color& c) { detail::draw_line_thick(a, b, w, c); }

    /// @brief Draw a dashed line (@p dash on, @p gap off) between render positions in the current draw colour.
    template<std::same_as <render_pos> P>
    void draw_line_dashed(P a, P b, float dash, float gap) { detail::draw_line_dashed(a, b, dash, gap); }
    /// @brief Draw a dashed line (@p dash on, @p gap off) between render positions in colour @p c.
    template<std::same_as <render_pos> P>
    void draw_line_dashed(P a, P b, float dash, float gap, const color& c) {
        detail::draw_line_dashed(a, b, dash, gap, c);
    }

    /// @brief Draw a dotted line (dots @p spacing apart) between render positions in the current draw colour.
    template<std::same_as <render_pos> P>
    void draw_line_dotted(P a, P b, float spacing) { detail::draw_line_dotted(a, b, spacing); }
    /// @brief Draw a dotted line (dots @p spacing apart) between render positions in colour @p c.
    template<std::same_as <render_pos> P>
    void draw_line_dotted(P a, P b, float spacing, const color& c) {
        detail::draw_line_dotted(a, b, spacing, c);
    }

    /// @brief Draw an arrow from @p from to @p to (head length @p head_size, half-angle @p head_angle degrees)
    ///        in the current draw colour.
    template<std::same_as <render_pos> P>
    void draw_arrow(P from, P to, float head_size = 8.0f, float head_angle = 30.0f, float thickness = 1.0f) {
        detail::draw_arrow(from, to, head_size, head_angle, thickness);
    }
    /// @brief Draw a 1px arrow from @p from to @p to in colour @p c.
    template<std::same_as <render_pos> P>
    void draw_arrow(P from, P to, float head_size, float head_angle, const color& c) {
        detail::draw_arrow(from, to, head_size, head_angle, 1.0f, c);
    }
    /// @brief Draw an arrow from @p from to @p to with stroke @p thickness in colour @p c.
    template<std::same_as <render_pos> P>
    void draw_arrow(P from, P to, float head_size, float head_angle, float thickness, const color& c) {
        detail::draw_arrow(from, to, head_size, head_angle, thickness, c);
    }

    /// @brief Draw an X centred at @p centre, spanning @p size × @p size, in the current draw colour.
    template<std::same_as <render_pos> P>
    void draw_cross(P centre, float size = 5.0f, float thickness = 1.0f) {
        detail::draw_cross(centre, size, thickness);
    }
    /// @brief Draw a 1px X centred at @p centre, spanning @p size × @p size, in colour @p c.
    template<std::same_as <render_pos> P>
    void draw_cross(P centre, float size, const color& c) { detail::draw_cross(centre, size, 1.0f, c); }
    /// @brief Draw an X centred at @p centre, spanning @p size × @p size, with stroke @p thickness in colour @p c.
    template<std::same_as <render_pos> P>
    void draw_cross(P centre, float size, float thickness, const color& c) {
        detail::draw_cross(centre, size, thickness, c);
    }

    /// @brief Draw the outline of render rectangle @p r in the current draw colour.
    template<std::same_as <render_rect> R>
    void draw_rect(const R& r) { detail::draw_rect(r); }
    /// @brief Draw the outline of render rectangle @p r in colour @p c.
    template<std::same_as <render_rect> R>
    void draw_rect(const R& r, const color& c) { detail::draw_rect(r, c); }

    /// @brief Fill render rectangle @p r with the current draw colour.
    template<std::same_as <render_rect> R>
    void draw_rect_fill(const R& r) { detail::draw_rect_fill(r); }
    /// @brief Fill render rectangle @p r with colour @p c.
    template<std::same_as <render_rect> R>
    void draw_rect_fill(const R& r, const color& c) { detail::draw_rect_fill(r, c); }

    /// @brief Draw a circle outline. The circle rasterizer is integer-only, so @p centre and
    ///        @p radius are rounded to whole pixels regardless of the pixel_snap policy.
    template<std::same_as <render_pos> P>
    void draw_circle(P centre, float radius) { detail::draw_circle(centre, radius); }
    /// @copydoc draw_circle(P, float)
    template<std::same_as <render_pos> P>
    void draw_circle(P centre, float radius, const color& c) { detail::draw_circle(centre, radius, c); }

    /// @brief Draw a filled circle. Rounded to whole pixels like draw_circle(P, float).
    template<std::same_as <render_pos> P>
    void draw_circle_fill(P centre, float radius) { detail::draw_circle_fill(centre, radius); }
    /// @copydoc draw_circle_fill(P, float)
    template<std::same_as <render_pos> P>
    void draw_circle_fill(P centre, float radius, const color& c) {
        detail::draw_circle_fill(centre, radius, c);
    }

    /// @brief Draw a triangle's outline, as draw_triangle(const point&, const point&, const point&)
    ///        does. The triangle rasterizer is integer-only, so the corners are rounded to whole
    ///        pixels regardless of the pixel_snap policy. @throws when a corner is not finite.
    template<std::same_as <render_pos> P>
    void draw_triangle(P p1, P p2, P p3) { detail::draw_triangle(p1, p2, p3); }
    /// @copydoc draw_triangle(P, P, P)
    template<std::same_as <render_pos> P>
    void draw_triangle(P p1, P p2, P p3, const color& c) { detail::draw_triangle(p1, p2, p3, c); }

    /// @brief Fill a triangle, as draw_triangle_fill(const point&, const point&, const point&)
    ///        does, its corners rounded like draw_triangle(P, P, P)'s. @throws when a corner is
    ///        not finite.
    template<std::same_as <render_pos> P>
    void draw_triangle_fill(P p1, P p2, P p3) { detail::draw_triangle_fill(p1, p2, p3); }
    /// @copydoc draw_triangle_fill(P, P, P)
    template<std::same_as <render_pos> P>
    void draw_triangle_fill(P p1, P p2, P p3, const color& c) { detail::draw_triangle_fill(p1, p2, p3, c); }

    // ---- world-space overloads ------------------------------------------------------------------
    // A shape at a world_pos goes through the current scene's camera, as a picture does, and
    // every length scales with the zoom, so a world drawn at zoom 2 is the world at zoom 1
    // scaled: sizes, radii, head sizes, widths and the line style's lengths. A world_pos names
    // the world pixel whose top-left it is, as a render_pos names a render pixel, and lines
    // run through the centres of the world pixels they join. The calls without a width draw
    // one world pixel wide: zoom render pixels, and never less than one, so a zoomed-out world
    // keeps its lines; up to zoom 1 they are their one-pixel render forms. Given widths are
    // width × zoom with the same floor, and the line style's lengths are times the zoom, at
    // least one pixel. Text at a world_pos keeps its own size (draw_text.hh).
    //
    // Templates, as the render forms are, so a braced `{x, y}` keeps selecting the integer
    // overload. Every call ENFORCEs a camera (set_camera()), as draw_picture() at a world_pos
    // does, and its widths and pattern lengths positive and finite, its sizes and radii finite
    // and not negative.

    namespace detail {
        NEUTRINO_EXPORT void draw_point(world_pos p);
        NEUTRINO_EXPORT void draw_point(world_pos p, const color& c);
        NEUTRINO_EXPORT void draw_line(world_pos a, world_pos b);
        NEUTRINO_EXPORT void draw_line(world_pos a, world_pos b, const color& c);
        NEUTRINO_EXPORT void draw_line_aa(world_pos a, world_pos b);
        NEUTRINO_EXPORT void draw_line_aa(world_pos a, world_pos b, const color& c);
        NEUTRINO_EXPORT void draw_line_thick(world_pos a, world_pos b, float w);
        NEUTRINO_EXPORT void draw_line_thick(world_pos a, world_pos b, float w, const color& c);
        NEUTRINO_EXPORT void draw_line_dashed(world_pos a, world_pos b, float dash, float gap);
        NEUTRINO_EXPORT void draw_line_dashed(world_pos a, world_pos b, float dash, float gap, const color& c);
        NEUTRINO_EXPORT void draw_line_dotted(world_pos a, world_pos b, float spacing);
        NEUTRINO_EXPORT void draw_line_dotted(world_pos a, world_pos b, float spacing, const color& c);
        NEUTRINO_EXPORT void draw_arrow(world_pos from, world_pos to, float head_size, float head_angle,
                                        float thickness);
        NEUTRINO_EXPORT void draw_arrow(world_pos from, world_pos to, float head_size, float head_angle,
                                        float thickness, const color& c);
        NEUTRINO_EXPORT void draw_cross(world_pos centre, float size, float thickness);
        NEUTRINO_EXPORT void draw_cross(world_pos centre, float size, float thickness, const color& c);
        NEUTRINO_EXPORT void draw_rect(const world_bounds& b);
        NEUTRINO_EXPORT void draw_rect(const world_bounds& b, const color& c);
        NEUTRINO_EXPORT void draw_rect_fill(const world_bounds& b);
        NEUTRINO_EXPORT void draw_rect_fill(const world_bounds& b, const color& c);
        NEUTRINO_EXPORT void draw_circle(world_pos centre, float radius);
        NEUTRINO_EXPORT void draw_circle(world_pos centre, float radius, const color& c);
        NEUTRINO_EXPORT void draw_circle_fill(world_pos centre, float radius);
        NEUTRINO_EXPORT void draw_circle_fill(world_pos centre, float radius, const color& c);
        NEUTRINO_EXPORT void draw_triangle(world_pos p1, world_pos p2, world_pos p3);
        NEUTRINO_EXPORT void draw_triangle(world_pos p1, world_pos p2, world_pos p3, const color& c);
        NEUTRINO_EXPORT void draw_triangle_fill(world_pos p1, world_pos p2, world_pos p3);
        NEUTRINO_EXPORT void draw_triangle_fill(world_pos p1, world_pos p2, world_pos p3, const color& c);
    }

    /// @brief Draw the world pixel @p p, through the camera: a square zoom render pixels across,
    ///        at least one, in the current draw colour.
    template<std::same_as <world_pos> P>
    void draw_point(P p) { detail::draw_point(p); }
    /// @brief Draw the world pixel @p p in colour @p c. @see draw_point(P)
    template<std::same_as <world_pos> P>
    void draw_point(P p, const color& c) { detail::draw_point(p, c); }

    /// @brief Draw a line one world pixel wide between world positions @p a and @p b, through the
    ///        camera, in the current draw colour and the scene's line style, its lengths times the
    ///        zoom.
    template<std::same_as <world_pos> P>
    void draw_line(P a, P b) { detail::draw_line(a, b); }
    /// @brief Draw a line one world pixel wide between world positions in colour @p c. @see draw_line(P, P)
    template<std::same_as <world_pos> P>
    void draw_line(P a, P b, const color& c) { detail::draw_line(a, b, c); }

    /// @brief Draw an anti-aliased line between world positions, through the camera, in the current
    ///        draw colour: anti-aliased while one render pixel wide, up to zoom 1; past it a line one
    ///        world pixel wide, as draw_line().
    template<std::same_as <world_pos> P>
    void draw_line_aa(P a, P b) { detail::draw_line_aa(a, b); }
    /// @brief Draw an anti-aliased line between world positions in colour @p c. @see draw_line_aa(P, P)
    template<std::same_as <world_pos> P>
    void draw_line_aa(P a, P b, const color& c) { detail::draw_line_aa(a, b, c); }

    /// @brief Draw a line @p w world pixels wide between world positions, through the camera, in the
    ///        current draw colour: w × zoom render pixels, at least one, with round ends.
    template<std::same_as <world_pos> P>
    void draw_line_thick(P a, P b, float w) { detail::draw_line_thick(a, b, w); }
    /// @brief Draw a line @p w world pixels wide between world positions in colour @p c.
    /// @see draw_line_thick(P, P, float)
    template<std::same_as <world_pos> P>
    void draw_line_thick(P a, P b, float w, const color& c) { detail::draw_line_thick(a, b, w, c); }

    /// @brief Draw a dashed line between world positions, through the camera, in the current draw
    ///        colour: dashes of @p dash and gaps of @p gap world pixels, times the zoom, at least one
    ///        pixel; one world pixel wide.
    template<std::same_as <world_pos> P>
    void draw_line_dashed(P a, P b, float dash, float gap) { detail::draw_line_dashed(a, b, dash, gap); }
    /// @brief Draw a dashed line between world positions in colour @p c. @see draw_line_dashed(P, P, float, float)
    template<std::same_as <world_pos> P>
    void draw_line_dashed(P a, P b, float dash, float gap, const color& c) {
        detail::draw_line_dashed(a, b, dash, gap, c);
    }

    /// @brief Draw a dotted line between world positions, through the camera, in the current draw
    ///        colour: dots @p spacing world pixels apart, times the zoom, at least one pixel.
    template<std::same_as <world_pos> P>
    void draw_line_dotted(P a, P b, float spacing) { detail::draw_line_dotted(a, b, spacing); }
    /// @brief Draw a dotted line between world positions in colour @p c. @see draw_line_dotted(P, P, float)
    template<std::same_as <world_pos> P>
    void draw_line_dotted(P a, P b, float spacing, const color& c) { detail::draw_line_dotted(a, b, spacing, c); }

    /// @brief Draw an arrow between world positions, through the camera, in the current draw colour:
    ///        its head @p head_size world pixels long and its stroke @p thickness world pixels, both
    ///        times the zoom (the stroke at least one pixel).
    template<std::same_as <world_pos> P>
    void draw_arrow(P from, P to, float head_size = 8.0f, float head_angle = 30.0f, float thickness = 1.0f) {
        detail::draw_arrow(from, to, head_size, head_angle, thickness);
    }
    /// @brief Draw an arrow one world pixel thick between world positions in colour @p c.
    /// @see draw_arrow(P, P, float, float, float)
    template<std::same_as <world_pos> P>
    void draw_arrow(P from, P to, float head_size, float head_angle, const color& c) {
        detail::draw_arrow(from, to, head_size, head_angle, 1.0f, c);
    }
    /// @brief Draw an arrow between world positions with stroke @p thickness in colour @p c.
    /// @see draw_arrow(P, P, float, float, float)
    template<std::same_as <world_pos> P>
    void draw_arrow(P from, P to, float head_size, float head_angle, float thickness, const color& c) {
        detail::draw_arrow(from, to, head_size, head_angle, thickness, c);
    }

    /// @brief Draw an X at world position @p centre, through the camera, spanning @p size × @p size
    ///        world pixels with stroke @p thickness, both times the zoom (the stroke at least one
    ///        pixel), in the current draw colour.
    template<std::same_as <world_pos> P>
    void draw_cross(P centre, float size = 5.0f, float thickness = 1.0f) {
        detail::draw_cross(centre, size, thickness);
    }
    /// @brief Draw an X one world pixel thick at world position @p centre in colour @p c.
    /// @see draw_cross(P, float, float)
    template<std::same_as <world_pos> P>
    void draw_cross(P centre, float size, const color& c) { detail::draw_cross(centre, size, 1.0f, c); }
    /// @brief Draw an X at world position @p centre with stroke @p thickness in colour @p c.
    /// @see draw_cross(P, float, float)
    template<std::same_as <world_pos> P>
    void draw_cross(P centre, float size, float thickness, const color& c) {
        detail::draw_cross(centre, size, thickness, c);
    }

    /// @brief Draw the border of the world area @p b, through the camera, one world pixel wide
    ///        inside it (zoom render pixels, at least one), in the current draw colour.
    template<std::same_as <world_bounds> B>
    void draw_rect(const B& b) { detail::draw_rect(b); }
    /// @brief Draw the border of the world area @p b in colour @p c. @see draw_rect(const B&)
    template<std::same_as <world_bounds> B>
    void draw_rect(const B& b, const color& c) { detail::draw_rect(b, c); }
    /// @brief Fill the world area @p b, through the camera, in the current draw colour.
    template<std::same_as <world_bounds> B>
    void draw_rect_fill(const B& b) { detail::draw_rect_fill(b); }
    /// @brief Fill the world area @p b in colour @p c.
    template<std::same_as <world_bounds> B>
    void draw_rect_fill(const B& b, const color& c) { detail::draw_rect_fill(b, c); }

    /// @brief Draw a circle of @p radius world pixels about the world pixel @p centre, through the
    ///        camera, one world pixel wide (zoom render pixels, at least one), in the current draw
    ///        colour.
    template<std::same_as <world_pos> P>
    void draw_circle(P centre, float radius) { detail::draw_circle(centre, radius); }
    /// @brief Draw a circle of @p radius world pixels about the world pixel @p centre in colour @p c.
    template<std::same_as <world_pos> P>
    void draw_circle(P centre, float radius, const color& c) { detail::draw_circle(centre, radius, c); }
    /// @brief Fill a circle of @p radius world pixels about the world pixel @p centre, through the
    ///        camera, in the current draw colour.
    template<std::same_as <world_pos> P>
    void draw_circle_fill(P centre, float radius) { detail::draw_circle_fill(centre, radius); }
    /// @brief Fill a circle of @p radius world pixels about the world pixel @p centre in colour @p c.
    template<std::same_as <world_pos> P>
    void draw_circle_fill(P centre, float radius, const color& c) { detail::draw_circle_fill(centre, radius, c); }

    /// @brief Draw the outline of the triangle whose corners are the world pixels @p p1, @p p2
    ///        and @p p3, through the camera, in the current draw colour. Up to zoom 1 it is the
    ///        render triangle at the pixels the corners name. Past it, it is the world pixels of
    ///        the triangle at zoom 1, each a square zoom render pixels across: the corners are
    ///        taken in whole world pixels from the topmost, leftmost one, and the pixels are
    ///        those draw_triangle(const point&, const point&, const point&) draws.
    template<std::same_as <world_pos> P>
    void draw_triangle(P p1, P p2, P p3) { detail::draw_triangle(p1, p2, p3); }
    /// @brief Draw the outline of the triangle with corner world pixels @p p1, @p p2, @p p3 in
    ///        colour @p c. @see draw_triangle(P, P, P)
    template<std::same_as <world_pos> P>
    void draw_triangle(P p1, P p2, P p3, const color& c) { detail::draw_triangle(p1, p2, p3, c); }
    /// @brief Fill the triangle whose corners are the world pixels @p p1, @p p2 and @p p3,
    ///        through the camera, in the current draw colour: the pixels its outline,
    ///        draw_triangle(P, P, P), covers and all they enclose.
    template<std::same_as <world_pos> P>
    void draw_triangle_fill(P p1, P p2, P p3) { detail::draw_triangle_fill(p1, p2, p3); }
    /// @brief Fill the triangle with corner world pixels @p p1, @p p2, @p p3 in colour @p c.
    ///        @see draw_triangle_fill(P, P, P)
    template<std::same_as <world_pos> P>
    void draw_triangle_fill(P p1, P p2, P p3, const color& c) { detail::draw_triangle_fill(p1, p2, p3, c); }
}
