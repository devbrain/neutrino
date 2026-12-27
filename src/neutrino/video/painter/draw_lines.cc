//
// Created by igor on 09/12/2026.
//

#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/device.hh>
#include <euler/geometry/polygon.hh>
#include <failsafe/enforce.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

#include "video/painter/draw_common.hh"
#include "video/painter/line_mesh.hh"
#include "video/painter/polygon_fill.hh"

namespace neutrino {
    using namespace detail::drawing;

    namespace detail::drawing {
        void check_line_params(const line_params& p) {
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
    }

    namespace {
        [[nodiscard]] std::uint8_t channel(float f) noexcept {
            return static_cast <std::uint8_t>(std::lround(std::clamp(f, 0.0f, 1.0f) * 255.0f));
        }

        // @p mesh on the bound canvas @p canvas: each triangle filled on the CPU as a GPU fills
        // it, the pixels whose centres lie inside by the top-left rule, in the vertices' colour,
        // under the painter's blend and clip. ENFORCE: every vertex has one colour.
        [[nodiscard]] sdlpp::expected <void, std::string> fill_mesh(const detail::canvas_binding& canvas,
                                                                   const line_mesh& mesh) {
            if (mesh.vertices.empty()) {
                return {};
            }
            const sdlpp::fcolor& first = mesh.vertices.front().color;
            for (const sdlpp::vertex& v : mesh.vertices) {
                ENFORCE(v.color.r == first.r && v.color.g == first.g && v.color.b == first.b && v.color.a == first.a,
                        "a line whose colour changes along or across it (a gradient) draws only on a GPU target, "
                        "not inside WITH_TARGET(canvas)");
            }
            sdlpp::surface_renderer& r = paint(canvas, color{channel(first.r), channel(first.g), channel(first.b),
                                                            channel(first.a)}, reads_line::no);
            // A canvas puts pixel centres on whole coordinates, half a pixel from a GPU's.
            std::array <sdlpp::point <double>, 3> corners{};
            for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
                for (std::size_t k = 0; k < 3; ++k) {
                    const auto index = static_cast <std::size_t>(mesh.indices[i + k]);
                    const sdlpp::render_pos& at = mesh.vertices[index].position;
                    corners[k] = {static_cast <double>(at.x) - 0.5, static_cast <double>(at.y) - 0.5};
                }
                if (auto filled = r.fill_polygon_area(corners); !filled) {
                    return filled;
                }
            }
            return {};
        }

        // Draws @p mesh on the target bound now: one geometry draw on the GPU, or its triangles
        // filled on a bound canvas.
        void draw_mesh_on_target(const line_mesh& mesh) {
            if (const detail::canvas_binding* canvas = detail::bound_canvas()) {
                DRAW_CHECK(fill_mesh(*canvas, mesh));
                return;
            }
            // The draw colour is set too, from the painter state, so nothing is left from an
            // earlier call; the vertices' colours are what is drawn.
            (void) paint(painter().draw_color);
            DRAW_CHECK(get_renderer().render_geometry(mesh.vertices, mesh.indices));
        }

        // Whether @p a and @p b are one point of a line (line_same_point).
        [[nodiscard]] bool same_point(render_pos a, render_pos b) noexcept {
            return std::hypot(a.x - b.x, a.y - b.y) < line_same_point;
        }

        // The pixel centres a polyline runs through, rebuilt at each call in a scratch buffer
        // that keeps its capacity: each point named snapped by the policy and moved to its
        // pixel's centre, or taken as it is when @p kind says the points are the centres,
        // points in a row closer than line_same_point once, and a closed polyline's last point
        // dropped when it is its first again. ENFORCE: every point is finite.
        [[nodiscard]] const std::vector <render_pos>& centres(std::span <const render_pos> points, closed shape,
                                                              line_points kind) {
            static std::vector <render_pos> buffer;
            buffer.clear();
            const bool snap = snapping();
            for (const render_pos& point : points) {
                ENFORCE(std::isfinite(point.x) && std::isfinite(point.y), "draw_polyline: a point is not finite:",
                        point.x, point.y);
                const render_pos c = kind == line_points::centres ? point
                                                                 : snap_pos(point, snap) + render_delta{0.5f, 0.5f};
                if (buffer.empty() || !same_point(buffer.back(), c)) {
                    buffer.push_back(c);
                }
            }
            if (shape == closed::yes && buffer.size() > 2 && same_point(buffer.back(), buffer.front())) {
                buffer.pop_back();
            }
            return buffer;
        }

        // A polyline through @p points, given as @p kind says, with the pattern @p style, in
        // @p base where @p p has no gradient: one draw.
        void draw_lines(std::span <const render_pos> points, const line_params& p, closed shape, const color& base,
                        const line_style& style, line_points kind = line_points::named) {
            require_scene();
            check_line_params(p);
            const auto& through = centres(points, shape, kind);
            if (through.size() < 2 || !target_draws()) {
                return;
            }
            static line_mesh mesh;
            mesh.vertices.clear();
            mesh.indices.clear();
            build_line(mesh, through, shape, p, style, base);
            if (mesh.indices.empty()) {
                return;
            }
            draw_mesh_on_target(mesh);
        }

        // The corners of a polygon to fill as given, rebuilt at each call in a scratch buffer that
        // keeps its capacity: points in a row closer than line_same_point once, and a last point
        // that close to the first dropped. ENFORCE: every point is finite.
        [[nodiscard]] const std::vector <euler::point2f>& corners(std::span <const render_pos> points) {
            static std::vector <euler::point2f> buffer;
            buffer.clear();
            for (const render_pos& p : points) {
                ENFORCE(std::isfinite(p.x) && std::isfinite(p.y), "fill_polygon: a point is not finite:", p.x, p.y);
                if (buffer.empty() || !same_point(render_pos{buffer.back().x, buffer.back().y}, p)) {
                    buffer.push_back({p.x, p.y});
                }
            }
            if (buffer.size() > 2 && same_point(render_pos{buffer.back().x, buffer.back().y},
                                                render_pos{buffer.front().x, buffer.front().y})) {
                buffer.pop_back();
            }
            return buffer;
        }

        // Whether every corner of @p polygon, two or more of them, lies on one line.
        [[nodiscard]] bool on_one_line(std::span <const euler::point2f> polygon) noexcept {
            const double ax = static_cast <double>(polygon[0].x);
            const double ay = static_cast <double>(polygon[0].y);
            const double bx = static_cast <double>(polygon[1].x) - ax;
            const double by = static_cast <double>(polygon[1].y) - ay;
            for (std::size_t i = 2; i < polygon.size(); ++i) {
                const double cx = static_cast <double>(polygon[i].x) - ax;
                const double cy = static_cast <double>(polygon[i].y) - ay;
                if (bx * cy - by * cx != 0.0) {
                    return false;
                }
            }
            return true;
        }
    }

    namespace detail::drawing {
        std::span <const euler::point2f> polygon_to_fill(std::span <const render_pos> points) {
            const std::span <const euler::point2f> polygon(corners(points));
            if (polygon.size() < 3 || on_one_line(polygon)) {
                return {};
            }
            ENFORCE(euler::geometry::is_convex(polygon) || euler::geometry::is_simple(polygon),
                    "fill_polygon: the polygon is not simple: an edge crosses or touches another");
            return polygon;
        }
    }

    namespace {
        // The polygon with corners @p points in @p c: one draw.
        void fill(std::span <const render_pos> points, const color& c) {
            require_scene();
            const std::span <const euler::point2f> polygon = polygon_to_fill(points);
            if (polygon.empty()) {
                return;
            }
            if (!target_draws()) {
                return;
            }
            const std::vector <int> triangles = euler::geometry::triangulate <int>(polygon);
            if (triangles.empty()) {
                return;
            }
            static line_mesh mesh;
            mesh.vertices.clear();
            mesh.indices.clear();
            const sdlpp::fcolor colour = vertex_tint(c, alpha_mode::straight);
            // The polygon is checked and cut as given; the snapping policy rounds only the corners
            // drawn, as draw_geometry rounds its vertices, so rounding cannot fail a polygon.
            const bool snap = snapping();
            for (const euler::point2f& p : polygon) {
                const render_pos at = snap_pos(render_pos{p.x, p.y}, snap);
                mesh.vertices.push_back(sdlpp::vertex{.position = sdlpp::render_pos{at.x, at.y}, .color = colour,
                                                      .tex_coord = {}});
            }
            // No two triangles in a row share two corners, so the software renderer's rectangle
            // shortcut keeps off (append_triangle).
            for (std::size_t i = 0; i < triangles.size(); i += 3) {
                append_triangle(mesh, triangles[i], triangles[i + 1], triangles[i + 2]);
            }
            draw_mesh_on_target(mesh);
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
                draw_lines(points, p, closed::no, c, painter().line);
            }

            std::optional <std::array <render_pos, 2>> arrow_head(render_pos from, render_pos to, float head_size,
                                                                  float head_angle) {
                const float dx = to.x - from.x;
                const float dy = to.y - from.y;
                const float length = std::sqrt(dx * dx + dy * dy);
                if (!(length > 0.0f) || !(head_size > 0.0f)) {
                    return std::nullopt;
                }
                const float ux = dx / length;
                const float uy = dy / length;
                const float rad = head_angle * std::numbers::pi_v <float> / 180.0f;
                const float cos_a = std::cos(rad);
                const float sin_a = std::sin(rad);
                // The shaft's direction turned back, and head_angle to either side.
                const render_pos one{-ux * cos_a + uy * sin_a, -ux * sin_a - uy * cos_a};
                const render_pos other{-ux * cos_a - uy * sin_a, ux * sin_a - uy * cos_a};
                return std::array <render_pos, 2>{render_pos{to.x + head_size * one.x, to.y + head_size * one.y},
                                                  render_pos{to.x + head_size * other.x, to.y + head_size * other.y}};
            }

            void draw_polyline_with(std::span <const render_pos> points, const line_params& p, closed shape,
                                    const color& c, const line_style& style, line_points kind) {
                draw_lines(points, p, shape, c, style, kind);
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
        draw_lines(points, p, shape, painter().draw_color, painter().line);
    }

    void draw_rect(const rect& r, const line_params& p) {
        require_scene();
        check_line_params(p);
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
            draw_lines(points, along, closed::no, painter().draw_color, painter().line);
            return;
        }
        const render_pos points[] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
        draw_lines(points, p, closed::yes, painter().draw_color, painter().line);
    }

    void fill_polygon(std::span <const render_pos> points) {
        fill(points, painter().draw_color);
    }

    void fill_polygon(std::span <const render_pos> points, const color& c) {
        fill(points, c);
    }

    void fill_polygon(std::span <const point> points) {
        fill(std::span <const render_pos>(converted(points)), painter().draw_color);
    }

    void fill_polygon(std::span <const point> points, const color& c) {
        fill(std::span <const render_pos>(converted(points)), c);
    }
}
