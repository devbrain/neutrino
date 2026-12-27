//
// Created by igor on 03/07/2026.
//

#include <neutrino/video/painter/primitives.hh>

#include <array>
#include <cmath>
#include <cstdlib>
#include <vector>

#include <failsafe/enforce.hh>

#include "video/painter/draw_common.hh"
#include "video/painter/line_mesh.hh"
#include "video/painter/triangle_raster.hh"

namespace neutrino {
    using namespace detail::drawing;

    namespace {
        // Normalizes a corner-pair rectangle (either diagonal) to x/y/w/h.
        [[nodiscard]] render_rect from_corners(int x1, int y1, int x2, int y2) noexcept {
            return {static_cast <float>(std::min(x1, x2)), static_cast <float>(std::min(y1, y2)),
                    static_cast <float>(std::abs(x2 - x1)), static_cast <float>(std::abs(y2 - y1))};
        }

        // The circle rasterizer is integer-only, so circles always round (documented in primitives.hh).
        [[nodiscard]] int whole(float v) noexcept {
            return static_cast <int>(std::lround(v));
        }

        // A render position as both renderers take one.
        [[nodiscard]] sdlpp::point <float> at(render_pos p) noexcept {
            return {p.x, p.y};
        }

        // A rectangle's outline: the border of the pixels its fill covers (pixel_area()), each
        // pixel once, as whole-pixel rows and columns that both targets fill alike. None when
        // the fill covers no pixel.
        [[nodiscard]] std::vector <sdlpp::rect <float>> border(const sdlpp::rect <float>& box) {
            const sdlpp::rect <double> area = pixel_area(box);
            std::vector <sdlpp::rect <float>> sides;
            if (!(area.w > 0.0) || !(area.h > 0.0)) {
                return sides;
            }
            const auto x = static_cast <float>(area.x);
            const auto y = static_cast <float>(area.y);
            const auto w = static_cast <float>(area.w);
            const auto h = static_cast <float>(area.h);
            sides.push_back({x, y, w, 1.0f});
            if (h > 1.0f) {
                sides.push_back({x, y + h - 1.0f, w, 1.0f});
            }
            if (h > 2.0f) {
                sides.push_back({x, y + 1.0f, 1.0f, h - 2.0f});
                if (w > 1.0f) {
                    sides.push_back({x + w - 1.0f, y + 1.0f, 1.0f, h - 2.0f});
                }
            }
            return sides;
        }

        // A rectangle's fill: SDL's on the GPU; on a canvas, the pixels the GPU fills.
        [[nodiscard]] sdlpp::expected <void, std::string> fill(sdlpp::renderer& r, const sdlpp::rect <float>& box) {
            return r.fill_rect(box);
        }

        [[nodiscard]] sdlpp::expected <void, std::string> fill(sdlpp::surface_renderer& r,
                                                              const sdlpp::rect <float>& box) {
            return r.fill_rect(pixel_area(box));
        }

        // The pixel a triangle's corner names. The triangle rasterizer is integer-only too, so
        // a render position rounds as a circle's centre does. ENFORCE: finite.
        [[nodiscard]] corner_pixel corner_of(render_pos p) {
            ENFORCE(std::isfinite(p.x) && std::isfinite(p.y), "a triangle's corner is not finite:", p.x, p.y);
            return {std::round(static_cast <double>(p.x)), std::round(static_cast <double>(p.y))};
        }

        [[nodiscard]] corner_pixel corner_of(const point& p) noexcept {
            return {static_cast <double>(p.x), static_cast <double>(p.y)};
        }

        // The pixels of @p part of the triangle with corner pixels @p corners on the bound
        // target, in @p c: a rectangle one pixel high for each run of a row, all in one draw on
        // the GPU.
        void draw_triangle_part(const std::array <corner_pixel, 3>& corners, triangle_part part,
                                const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const dim units = target_units();
            static std::vector <pixel_run> runs;
            static std::vector <sdlpp::rect <float>> rows;
            triangle_runs(corners, part, rect{0, 0, units.width, units.height}, runs);
            if (runs.empty()) {
                return;
            }
            rows.clear();
            for (const pixel_run& r : runs) {
                rows.push_back({static_cast <float>(r.first), static_cast <float>(r.y),
                                static_cast <float>(r.last - r.first + 1), 1.0f});
            }
            DRAW_CHECK(draw_on_target(c, reads_line::no, [&](auto& r) { return fill_rects(r, rows); }));
        }
    }

    // --- Float render-space implementations -------------------------------------------------------
    // Every primitive below is implemented once, here, on floats; the integer overloads forward,
    // except the triangles', which take their corners to the rasterizer as they are. The
    // overloads without a colour draw with the painter state's; one given is for that call only,
    // and the state does not change.

    namespace detail {
        void draw_point(render_pos p) {
            draw_point(p, painter().draw_color);
        }

        void draw_point(render_pos p, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            p = snap_pos(p, snapping());
            DRAW_CHECK(draw_on_target(c, reads_line::no, [&](auto& r) { return r.draw_point(at(p)); }));
        }

        void draw_line(render_pos a, render_pos b) {
            draw_line(a, b, painter().draw_color);
        }

        void draw_line(render_pos a, render_pos b, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            a = snap_pos(a, snap);
            b = snap_pos(b, snap);
            DRAW_CHECK(draw_on_target(c, reads_line::yes, [&](auto& r) { return r.draw_line(at(a), at(b)); }));
        }

        void draw_line_aa(render_pos a, render_pos b) {
            draw_line_aa(a, b, painter().draw_color);
        }

        void draw_line_aa(render_pos a, render_pos b, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            a = snap_pos(a, snap);
            b = snap_pos(b, snap);
            DRAW_CHECK(draw_on_target(c, reads_line::no, [&](auto& r) { return r.draw_line_aa(at(a), at(b)); }));
        }

        void draw_line_thick(render_pos a, render_pos b, float w) {
            draw_line_thick(a, b, w, painter().draw_color);
        }

        // A wide line with round ends, in the scene's line style.
        void draw_line_thick(render_pos a, render_pos b, float w, const sdlpp::color& c) {
            drawing::draw_thick_line(a, b, round_stroke(w), c);
        }

        void draw_line_dashed(render_pos a, render_pos b, float dash, float gap) {
            draw_line_dashed(a, b, dash, gap, painter().draw_color);
        }

        void draw_line_dashed(render_pos a, render_pos b, float dash, float gap, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            a = snap_pos(a, snap);
            b = snap_pos(b, snap);
            DRAW_CHECK(draw_on_target(c, reads_line::no, [&](auto& r) {
                return r.draw_line_dashed(at(a), at(b), dash, gap);
            }));
        }

        void draw_line_dotted(render_pos a, render_pos b, float spacing) {
            draw_line_dotted(a, b, spacing, painter().draw_color);
        }

        void draw_line_dotted(render_pos a, render_pos b, float spacing, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            a = snap_pos(a, snap);
            b = snap_pos(b, snap);
            DRAW_CHECK(draw_on_target(c, reads_line::no, [&](auto& r) {
                return r.draw_line_dotted(at(a), at(b), spacing);
            }));
        }

        void draw_arrow(render_pos from, render_pos to, float head_size, float head_angle, float thickness) {
            draw_arrow(from, to, head_size, head_angle, thickness, painter().draw_color);
        }

        // Thicker than a pixel, the shaft and the two sides of the head are wide lines with round
        // ends, as draw_line_thick draws; one pixel thick, sdlpp's lines.
        void draw_arrow(render_pos from, render_pos to, float head_size, float head_angle, float thickness,
                        const sdlpp::color& c) {
            if (thickness > 1.0f) {
                const line_params p = round_stroke(thickness);
                drawing::draw_thick_line(from, to, p, c);
                if (const auto head = drawing::arrow_head(from, to, head_size, head_angle)) {
                    for (const render_pos& end : *head) {
                        drawing::draw_thick_line(to, end, p, c);
                    }
                }
                return;
            }
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            from = snap_pos(from, snap);
            to = snap_pos(to, snap);
            DRAW_CHECK(draw_on_target(c, reads_line::yes, [&](auto& r) {
                return r.draw_arrow(at(from), at(to), head_size, head_angle, thickness);
            }));
        }

        void draw_cross(render_pos centre, float size, float thickness) {
            draw_cross(centre, size, thickness, painter().draw_color);
        }

        // Thicker than a pixel, the diagonals are wide lines with round ends, as draw_arrow's.
        void draw_cross(render_pos centre, float size, float thickness, const sdlpp::color& c) {
            if (thickness > 1.0f) {
                const line_params p = round_stroke(thickness);
                const float h = size / 2.0f;
                drawing::draw_thick_line({centre.x - h, centre.y - h}, {centre.x + h, centre.y + h}, p, c);
                drawing::draw_thick_line({centre.x - h, centre.y + h}, {centre.x + h, centre.y - h}, p, c);
                return;
            }
            if (!target_draws()) {
                return;
            }
            centre = snap_pos(centre, snapping());
            DRAW_CHECK(draw_on_target(c, reads_line::yes, [&](auto& r) {
                return r.draw_cross(at(centre), size, thickness);
            }));
        }

        void draw_rect(const render_rect& r) {
            draw_rect(r, painter().draw_color);
        }

        void draw_rect(const render_rect& r, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const std::vector <sdlpp::rect <float>> sides = border(to_sdl(r, snapping()));
            if (sides.empty()) {
                return;
            }
            DRAW_CHECK(draw_on_target(c, reads_line::no, [&](auto& on) { return fill_rects(on, sides); }));
        }

        void draw_rect_fill(const render_rect& r) {
            draw_rect_fill(r, painter().draw_color);
        }

        void draw_rect_fill(const render_rect& r, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            DRAW_CHECK(draw_on_target(c, reads_line::no, [&](auto& on) { return fill(on, to_sdl(r, snapping())); }));
        }

        void draw_circle(render_pos centre, float radius) {
            draw_circle(centre, radius, painter().draw_color);
        }

        void draw_circle(render_pos centre, float radius, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            DRAW_CHECK(draw_on_target(c, reads_line::no, [&](auto& r) {
                return r.draw_circle(point{whole(centre.x), whole(centre.y)}, whole(radius));
            }));
        }

        void draw_circle_fill(render_pos centre, float radius) {
            draw_circle_fill(centre, radius, painter().draw_color);
        }

        void draw_circle_fill(render_pos centre, float radius, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            DRAW_CHECK(draw_on_target(c, reads_line::no, [&](auto& r) {
                return r.fill_circle(point{whole(centre.x), whole(centre.y)}, whole(radius));
            }));
        }

        void draw_triangle(render_pos p1, render_pos p2, render_pos p3) {
            draw_triangle(p1, p2, p3, painter().draw_color);
        }

        void draw_triangle(render_pos p1, render_pos p2, render_pos p3, const sdlpp::color& c) {
            draw_triangle_part({corner_of(p1), corner_of(p2), corner_of(p3)}, triangle_part::outline, c);
        }

        void draw_triangle_fill(render_pos p1, render_pos p2, render_pos p3) {
            draw_triangle_fill(p1, p2, p3, painter().draw_color);
        }

        void draw_triangle_fill(render_pos p1, render_pos p2, render_pos p3, const sdlpp::color& c) {
            draw_triangle_part({corner_of(p1), corner_of(p2), corner_of(p3)}, triangle_part::fill, c);
        }
    }

    // --- Points ---

    void draw_point(int x, int y) {
        detail::draw_point(as_render(point{x, y}));
    }

    void draw_point(int x, int y, const sdlpp::color& c) {
        detail::draw_point(as_render(point{x, y}), c);
    }

    void draw_point(const point& p) {
        detail::draw_point(as_render(p));
    }

    void draw_point(const point& p, const sdlpp::color& c) {
        detail::draw_point(as_render(p), c);
    }

    // --- Lines ---

    void draw_line(int x1, int y1, int x2, int y2) {
        detail::draw_line(as_render(point{x1, y1}), as_render(point{x2, y2}));
    }

    void draw_line(int x1, int y1, int x2, int y2, const sdlpp::color& c) {
        detail::draw_line(as_render(point{x1, y1}), as_render(point{x2, y2}), c);
    }

    void draw_line(const point& p1, const point& p2) {
        detail::draw_line(as_render(p1), as_render(p2));
    }

    void draw_line(const point& p1, const point& p2, const sdlpp::color& c) {
        detail::draw_line(as_render(p1), as_render(p2), c);
    }

    void draw_line(const line& l) {
        detail::draw_line(as_render(l.start()), as_render(l.end()));
    }

    void draw_line(const line& l, const sdlpp::color& c) {
        detail::draw_line(as_render(l.start()), as_render(l.end()), c);
    }

    // --- Rectangles ---

    void draw_rect(int x1, int y1, int x2, int y2) {
        detail::draw_rect(from_corners(x1, y1, x2, y2));
    }

    void draw_rect(int x1, int y1, int x2, int y2, const sdlpp::color& c) {
        detail::draw_rect(from_corners(x1, y1, x2, y2), c);
    }

    void draw_rect(const rect& r) {
        detail::draw_rect(as_render(r));
    }

    void draw_rect(const rect& r, const sdlpp::color& c) {
        detail::draw_rect(as_render(r), c);
    }

    void draw_rect_fill(int x1, int y1, int x2, int y2) {
        detail::draw_rect_fill(from_corners(x1, y1, x2, y2));
    }

    void draw_rect_fill(int x1, int y1, int x2, int y2, const sdlpp::color& c) {
        detail::draw_rect_fill(from_corners(x1, y1, x2, y2), c);
    }

    void draw_rect_fill(const rect& r) {
        detail::draw_rect_fill(as_render(r));
    }

    void draw_rect_fill(const rect& r, const sdlpp::color& c) {
        detail::draw_rect_fill(as_render(r), c);
    }

    // --- Anti-aliased Lines ---

    void draw_line_aa(int x1, int y1, int x2, int y2) {
        detail::draw_line_aa(as_render(point{x1, y1}), as_render(point{x2, y2}));
    }

    void draw_line_aa(int x1, int y1, int x2, int y2, const sdlpp::color& c) {
        detail::draw_line_aa(as_render(point{x1, y1}), as_render(point{x2, y2}), c);
    }

    void draw_line_aa(const point& p1, const point& p2) {
        detail::draw_line_aa(as_render(p1), as_render(p2));
    }

    void draw_line_aa(const point& p1, const point& p2, const sdlpp::color& c) {
        detail::draw_line_aa(as_render(p1), as_render(p2), c);
    }

    void draw_line_aa(const line& l) {
        detail::draw_line_aa(as_render(l.start()), as_render(l.end()));
    }

    void draw_line_aa(const line& l, const sdlpp::color& c) {
        detail::draw_line_aa(as_render(l.start()), as_render(l.end()), c);
    }

    // --- Thick Lines ---

    void draw_line_thick(int x1, int y1, int x2, int y2, float w) {
        detail::draw_line_thick(as_render(point{x1, y1}), as_render(point{x2, y2}), w);
    }

    void draw_line_thick(int x1, int y1, int x2, int y2, float w, const sdlpp::color& c) {
        detail::draw_line_thick(as_render(point{x1, y1}), as_render(point{x2, y2}), w, c);
    }

    void draw_line_thick(const point& p1, const point& p2, float w) {
        detail::draw_line_thick(as_render(p1), as_render(p2), w);
    }

    void draw_line_thick(const point& p1, const point& p2, float w, const sdlpp::color& c) {
        detail::draw_line_thick(as_render(p1), as_render(p2), w, c);
    }

    void draw_line_thick(const line& l, float w) {
        detail::draw_line_thick(as_render(l.start()), as_render(l.end()), w);
    }

    void draw_line_thick(const line& l, float w, const sdlpp::color& c) {
        detail::draw_line_thick(as_render(l.start()), as_render(l.end()), w, c);
    }

    // --- Dashed Lines ---

    void draw_line_dashed(const point& p1, const point& p2, int dash, int gap) {
        detail::draw_line_dashed(as_render(p1), as_render(p2), static_cast <float>(dash), static_cast <float>(gap));
    }

    void draw_line_dashed(const point& p1, const point& p2, int dash, int gap, const sdlpp::color& c) {
        detail::draw_line_dashed(as_render(p1), as_render(p2), static_cast <float>(dash), static_cast <float>(gap),
                                 c);
    }

    void draw_line_dashed(const line& l, int dash, int gap) {
        draw_line_dashed(l.start(), l.end(), dash, gap);
    }

    void draw_line_dashed(const line& l, int dash, int gap, const sdlpp::color& c) {
        draw_line_dashed(l.start(), l.end(), dash, gap, c);
    }

    // --- Dotted Lines ---

    void draw_line_dotted(const point& p1, const point& p2, int spacing) {
        detail::draw_line_dotted(as_render(p1), as_render(p2), static_cast <float>(spacing));
    }

    void draw_line_dotted(const point& p1, const point& p2, int spacing, const sdlpp::color& c) {
        detail::draw_line_dotted(as_render(p1), as_render(p2), static_cast <float>(spacing), c);
    }

    void draw_line_dotted(const line& l, int spacing) {
        draw_line_dotted(l.start(), l.end(), spacing);
    }

    void draw_line_dotted(const line& l, int spacing, const sdlpp::color& c) {
        draw_line_dotted(l.start(), l.end(), spacing, c);
    }

    // --- Circles ---

    void draw_circle(int x1, int y1, int radius) {
        detail::draw_circle(as_render(point{x1, y1}), static_cast <float>(radius));
    }

    void draw_circle(int x1, int y1, int radius, const sdlpp::color& c) {
        detail::draw_circle(as_render(point{x1, y1}), static_cast <float>(radius), c);
    }

    void draw_circle(const circle& c) {
        detail::draw_circle(as_render(point{c.x, c.y}), static_cast <float>(c.radius));
    }

    void draw_circle(const circle& shape, const sdlpp::color& c) {
        detail::draw_circle(as_render(point{shape.x, shape.y}), static_cast <float>(shape.radius), c);
    }

    // --- Filled Circles ---

    void draw_circle_fill(int x1, int y1, int radius) {
        detail::draw_circle_fill(as_render(point{x1, y1}), static_cast <float>(radius));
    }

    void draw_circle_fill(int x1, int y1, int radius, const sdlpp::color& c) {
        detail::draw_circle_fill(as_render(point{x1, y1}), static_cast <float>(radius), c);
    }

    void draw_circle_fill(const circle& c) {
        detail::draw_circle_fill(as_render(point{c.x, c.y}), static_cast <float>(c.radius));
    }

    void draw_circle_fill(const circle& shape, const sdlpp::color& c) {
        detail::draw_circle_fill(as_render(point{shape.x, shape.y}), static_cast <float>(shape.radius), c);
    }

    // --- Triangles ---
    // The integer forms go to the rasterizer as they are, not through the render_pos forms:
    // a float would round a coordinate past 2^24.

    void draw_triangle(const point& p1, const point& p2, const point& p3) {
        draw_triangle(p1, p2, p3, painter().draw_color);
    }

    void draw_triangle(const point& p1, const point& p2, const point& p3, const sdlpp::color& c) {
        draw_triangle_part({corner_of(p1), corner_of(p2), corner_of(p3)}, triangle_part::outline, c);
    }

    void draw_triangle(int x1, int y1, int x2, int y2, int x3, int y3) {
        draw_triangle(point{x1, y1}, point{x2, y2}, point{x3, y3});
    }

    void draw_triangle(int x1, int y1, int x2, int y2, int x3, int y3, const sdlpp::color& c) {
        draw_triangle(point{x1, y1}, point{x2, y2}, point{x3, y3}, c);
    }

    void draw_triangle_fill(const point& p1, const point& p2, const point& p3) {
        draw_triangle_fill(p1, p2, p3, painter().draw_color);
    }

    void draw_triangle_fill(const point& p1, const point& p2, const point& p3, const sdlpp::color& c) {
        draw_triangle_part({corner_of(p1), corner_of(p2), corner_of(p3)}, triangle_part::fill, c);
    }

    void draw_triangle_fill(int x1, int y1, int x2, int y2, int x3, int y3) {
        draw_triangle_fill(point{x1, y1}, point{x2, y2}, point{x3, y3});
    }

    void draw_triangle_fill(int x1, int y1, int x2, int y2, int x3, int y3, const sdlpp::color& c) {
        draw_triangle_fill(point{x1, y1}, point{x2, y2}, point{x3, y3}, c);
    }

    // --- Arrows ---

    void draw_arrow(const point& from, const point& to, int head_size, float head_angle, float thickness) {
        detail::draw_arrow(as_render(from), as_render(to), static_cast <float>(head_size), head_angle, thickness);
    }

    void draw_arrow(const point& from, const point& to, int head_size, float head_angle, const sdlpp::color& c) {
        detail::draw_arrow(as_render(from), as_render(to), static_cast <float>(head_size), head_angle, 1.0f, c);
    }

    void draw_arrow(const point& from, const point& to, int head_size, float head_angle, float thickness,
                    const sdlpp::color& c) {
        detail::draw_arrow(as_render(from), as_render(to), static_cast <float>(head_size), head_angle, thickness, c);
    }

    void draw_arrow(const line& l, int head_size, float head_angle, float thickness) {
        draw_arrow(l.start(), l.end(), head_size, head_angle, thickness);
    }

    void draw_arrow(const line& l, int head_size, float head_angle, const sdlpp::color& c) {
        draw_arrow(l.start(), l.end(), head_size, head_angle, c);
    }

    void draw_arrow(const line& l, int head_size, float head_angle, float thickness, const sdlpp::color& c) {
        draw_arrow(l.start(), l.end(), head_size, head_angle, thickness, c);
    }

    // --- Crosses ---

    void draw_cross(const point& center, int size, float thickness) {
        detail::draw_cross(as_render(center), static_cast <float>(size), thickness);
    }

    void draw_cross(const point& center, int size, const sdlpp::color& c) {
        detail::draw_cross(as_render(center), static_cast <float>(size), 1.0f, c);
    }

    void draw_cross(const point& center, int size, float thickness, const sdlpp::color& c) {
        detail::draw_cross(as_render(center), static_cast <float>(size), thickness, c);
    }
}
