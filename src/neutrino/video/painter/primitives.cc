//
// Created by igor on 03/07/2026.
//

#include <neutrino/video/painter/primitives.hh>

#include <cmath>
#include <cstdlib>

#include "video/painter/draw_common.hh"
#include "video/painter/line_mesh.hh"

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
    }

    // --- Float render-space implementations -------------------------------------------------------
    // Every primitive below is implemented once, here, on floats; the integer overloads forward.
    // The overloads without a colour draw with the painter state's; one given is for that call
    // only, and the state does not change.

    namespace detail {
        void draw_point(render_pos p) {
            draw_point(p, painter().draw_color);
        }

        void draw_point(render_pos p, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            p = snap_pos(p, snapping());
            DRAW_CHECK(paint(c).draw_point(p.x, p.y));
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
            DRAW_CHECK(paint(c, reads_line::yes).draw_line(a.x, a.y, b.x, b.y));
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
            DRAW_CHECK(paint(c).draw_line_aa(a.x, a.y, b.x, b.y));
        }

        void draw_line_thick(render_pos a, render_pos b, float w) {
            draw_line_thick(a, b, w, painter().draw_color);
        }

        // A wide line with round ends (painter.md §2.17), in the scene's line style.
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
            DRAW_CHECK(paint(c).draw_line_dashed(a.x, a.y, b.x, b.y, dash, gap));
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
            DRAW_CHECK(paint(c).draw_line_dotted(a.x, a.y, b.x, b.y, spacing));
        }

        void draw_arrow(render_pos from, render_pos to, float head_size, float head_angle, float thickness) {
            draw_arrow(from, to, head_size, head_angle, thickness, painter().draw_color);
        }

        // Thicker than a pixel, the shaft and the two sides of the head are wide lines with round
        // ends, as draw_line_thick draws (painter.md §2.17); one pixel thick, sdlpp's lines.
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
            DRAW_CHECK(paint(c, reads_line::yes).draw_arrow(from.x, from.y, to.x, to.y, head_size, head_angle,
                                                            thickness));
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
            DRAW_CHECK(paint(c, reads_line::yes).draw_cross(centre.x, centre.y, size, thickness));
        }

        void draw_rect(const render_rect& r) {
            draw_rect(r, painter().draw_color);
        }

        void draw_rect(const render_rect& r, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            DRAW_CHECK(paint(c).draw_rect(to_sdl(r, snapping())));
        }

        void draw_rect_fill(const render_rect& r) {
            draw_rect_fill(r, painter().draw_color);
        }

        void draw_rect_fill(const render_rect& r, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            DRAW_CHECK(paint(c).fill_rect(to_sdl(r, snapping())));
        }

        void draw_circle(render_pos centre, float radius) {
            draw_circle(centre, radius, painter().draw_color);
        }

        void draw_circle(render_pos centre, float radius, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            DRAW_CHECK(paint(c).draw_circle(whole(centre.x), whole(centre.y), whole(radius)));
        }

        void draw_circle_fill(render_pos centre, float radius) {
            draw_circle_fill(centre, radius, painter().draw_color);
        }

        void draw_circle_fill(render_pos centre, float radius, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            DRAW_CHECK(paint(c).fill_circle(whole(centre.x), whole(centre.y), whole(radius)));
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
