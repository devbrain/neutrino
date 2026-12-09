//
// Created by igor on 09/12/2026.
//

#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/device.hh>
#include <failsafe/enforce.hh>

#include <cmath>
#include <vector>

#include "video/painter/draw_common.hh"
#include "video/painter/line_mesh.hh"

namespace neutrino {
    using namespace detail::drawing;

    namespace {
        // ENFORCE: @p p can be drawn, whatever the points.
        void check_params(const line_params& p) {
            ENFORCE(std::isfinite(p.width) && p.width > 0.0f, "line_params: the width must be positive and finite:",
                    p.width);
            ENFORCE(std::isfinite(p.cut_angle) && p.cut_angle >= 0.0f && p.cut_angle <= 180.0f,
                    "line_params: cut_angle must be within 0..180 degrees:", p.cut_angle);
            ENFORCE(p.ends == line_end::flat || p.ends == line_end::extended || p.ends == line_end::round,
                    "line_params: unknown line_end", static_cast <int>(p.ends));
            ENFORCE(p.corners == line_corner::sharp || p.corners == line_corner::cut
                    || p.corners == line_corner::round,
                    "line_params: unknown line_corner", static_cast <int>(p.corners));
        }

        // Whether @p a and @p b are one point of a line (line_same_point).
        [[nodiscard]] bool same_point(render_pos a, render_pos b) noexcept {
            return std::hypot(a.x - b.x, a.y - b.y) < line_same_point;
        }

        // The pixel centres a polyline runs through, rebuilt at each call in a scratch buffer
        // that keeps its capacity: each point snapped by the policy and moved to its pixel's
        // centre, points in a row closer than line_same_point once, and a closed polyline's
        // last point dropped when it is its first again. ENFORCE: every point is finite.
        [[nodiscard]] const std::vector <render_pos>& centres(std::span <const render_pos> points, closed shape) {
            static std::vector <render_pos> buffer;
            buffer.clear();
            const bool snap = snapping();
            for (const render_pos& point : points) {
                ENFORCE(std::isfinite(point.x) && std::isfinite(point.y), "draw_polyline: a point is not finite:",
                        point.x, point.y);
                const render_pos snapped = snap_pos(point, snap);
                const render_pos c{snapped.x + 0.5f, snapped.y + 0.5f};
                if (buffer.empty() || !same_point(buffer.back(), c)) {
                    buffer.push_back(c);
                }
            }
            if (shape == closed::yes && buffer.size() > 2 && same_point(buffer.back(), buffer.front())) {
                buffer.pop_back();
            }
            return buffer;
        }

        // A polyline through @p points, in @p base where @p p has no gradient: one draw.
        void draw_lines(std::span <const render_pos> points, const line_params& p, closed shape, const color& base) {
            require_scene();
            check_params(p);
            const auto& through = centres(points, shape);
            if (through.size() < 2 || !target_draws()) {
                return;
            }
            static line_mesh mesh;
            mesh.vertices.clear();
            mesh.indices.clear();
            build_line(mesh, through, shape, p, painter().line, base);
            if (mesh.indices.empty()) {
                return;
            }
            // The draw colour is set too, from the painter state, so nothing is left from an
            // earlier call; the vertices' colours are what is drawn.
            (void) paint(painter().draw_color);
            DRAW_CHECK(get_renderer().render_geometry(mesh.vertices, mesh.indices));
        }

        [[nodiscard]] std::vector <render_pos>& converted(std::span <const point> points) {
            static std::vector <render_pos> buffer;
            buffer.clear();
            for (const point& p : points) {
                buffer.push_back(as_render(p));
            }
            return buffer;
        }
    }

    namespace detail {
        void draw_line(render_pos a, render_pos b, const line_params& p) {
            drawing::draw_thick_line(a, b, p, painter().draw_color);
        }

        namespace drawing {
            void draw_thick_line(render_pos a, render_pos b, const line_params& p, const color& c) {
                const render_pos points[] = {a, b};
                draw_lines(points, p, closed::no, c);
            }
        }
    }

    void draw_line(const point& a, const point& b, const line_params& p) {
        detail::draw_line(as_render(a), as_render(b), p);
    }

    void draw_polyline(std::span <const point> points, const line_params& p, closed shape) {
        draw_polyline(std::span <const render_pos>(converted(points)), p, shape);
    }

    void draw_polyline(std::span <const render_pos> points, const line_params& p, closed shape) {
        draw_lines(points, p, shape, painter().draw_color);
    }

    void draw_rect(const rect& r, const line_params& p) {
        require_scene();
        check_params(p);
        if (r.w <= 0 || r.h <= 0) {
            return;
        }
        const float x0 = static_cast <float>(r.x);
        const float y0 = static_cast <float>(r.y);
        const float x1 = static_cast <float>(r.x + r.w - 1);
        const float y1 = static_cast <float>(r.y + r.h - 1);
        if (r.w == 1 || r.h == 1) {
            // The line along it, ending where the rectangle does.
            line_params along = p;
            along.ends = line_end::flat;
            const render_pos points[] = {{x0, y0}, {x1, y1}};
            draw_lines(points, along, closed::no, painter().draw_color);
            return;
        }
        const render_pos points[] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
        draw_lines(points, p, closed::yes, painter().draw_color);
    }
}
