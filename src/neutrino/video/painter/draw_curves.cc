//
// Created by igor on 09/12/2026.
//

#include <neutrino/video/painter/draw_curves.hh>

#include <euler/angles/degree.hh>
#include <euler/geometry/flatten.hh>
#include <failsafe/enforce.hh>

#include <cmath>

namespace neutrino {
    namespace {
        namespace geometry = euler::geometry;
        using euler_point = euler::point2f;

        void check_point(render_pos p, const char* what) {
            ENFORCE(std::isfinite(p.x) && std::isfinite(p.y), what, "a point is not finite:", p.x, p.y);
        }

        void check_tolerance(float tolerance, const char* what) {
            ENFORCE(std::isfinite(tolerance) && tolerance > 0.0f, what, "the tolerance must be positive and finite:",
                    tolerance);
        }

        void check_radius(float radius, const char* what) {
            ENFORCE(std::isfinite(radius) && radius >= 0.0f, what, "a radius must be finite and not negative:",
                    radius);
        }

        void check_angle(float degrees, const char* what) {
            ENFORCE(std::isfinite(degrees), what, "an angle is not finite:", degrees);
        }

        [[nodiscard]] euler_point to_euler(render_pos p) noexcept {
            return {p.x, p.y};
        }

        [[nodiscard]] std::vector <render_pos> to_render(const std::vector <euler_point>& points) {
            std::vector <render_pos> out;
            out.reserve(points.size());
            for (const euler_point& p : points) {
                out.push_back({p.x, p.y});
            }
            return out;
        }

        [[nodiscard]] geometry::closed to_euler(closed shape) noexcept {
            return shape == closed::yes ? geometry::closed::yes : geometry::closed::no;
        }
    }

    std::vector <render_pos> quadratic_bezier(render_pos p0, render_pos c, render_pos p1, float tolerance) {
        constexpr const char* what = "quadratic_bezier:";
        check_point(p0, what);
        check_point(c, what);
        check_point(p1, what);
        check_tolerance(tolerance, what);
        return to_render(geometry::quadratic_bezier(to_euler(p0), to_euler(c), to_euler(p1), tolerance));
    }

    std::vector <render_pos> cubic_bezier(render_pos p0, render_pos c0, render_pos c1, render_pos p1,
                                          float tolerance) {
        constexpr const char* what = "cubic_bezier:";
        check_point(p0, what);
        check_point(c0, what);
        check_point(c1, what);
        check_point(p1, what);
        check_tolerance(tolerance, what);
        return to_render(geometry::cubic_bezier(to_euler(p0), to_euler(c0), to_euler(c1), to_euler(p1), tolerance));
    }

    std::vector <render_pos> catmull_rom(std::span <const render_pos> through, closed shape, float tolerance) {
        constexpr const char* what = "catmull_rom:";
        std::vector <euler_point> points;
        points.reserve(through.size());
        for (const render_pos& p : through) {
            check_point(p, what);
            points.push_back(to_euler(p));
        }
        check_tolerance(tolerance, what);
        return to_render(geometry::catmull_rom(std::span <const euler_point>(points), to_euler(shape), tolerance));
    }

    std::vector <render_pos> arc(render_pos centre, float radius, float from_degrees, float to_degrees,
                                 float tolerance) {
        constexpr const char* what = "arc:";
        check_point(centre, what);
        check_radius(radius, what);
        check_angle(from_degrees, what);
        check_angle(to_degrees, what);
        check_tolerance(tolerance, what);
        return to_render(geometry::arc(to_euler(centre), radius, euler::degree <float>(from_degrees),
                                       euler::degree <float>(to_degrees), tolerance));
    }

    std::vector <render_pos> ellipse(render_pos centre, float rx, float ry, float tolerance) {
        constexpr const char* what = "ellipse:";
        check_point(centre, what);
        check_radius(rx, what);
        check_radius(ry, what);
        check_tolerance(tolerance, what);
        return to_render(geometry::ellipse(to_euler(centre), rx, ry, tolerance));
    }
}
