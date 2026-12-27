//
// Created by igor on 20/12/2026.
//
// The world_pos forms of the shape and text calls: through the current
// scene's camera, every length scaled by its zoom like a picture, widths at least one render
// pixel, text at its own pixel size.
//
// A world_pos names the world pixel whose top-left it is, as a render_pos names a render
// pixel, and a line runs through the centres of the world pixels it joins, so a world drawn
// at zoom 2 is the world at zoom 1 scaled. Up to zoom 1 the one-pixel calls are their render
// forms at the pixels named; past it they are wide lines one world pixel wide, and a
// triangle is its world pixels, squares as wide as the zoom.

#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/painter/primitives.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

#include <failsafe/enforce.hh>

#include "video/painter/camera_projection.hh"
#include "video/painter/draw_common.hh"
#include "video/painter/line_mesh.hh"
#include "video/painter/triangle_raster.hh"

namespace neutrino {
    using namespace detail::drawing;

    namespace {
        // The current scene's camera's zoom: how many render pixels a world pixel takes.
        // ENFORCE: a scene is current and it has set a camera.
        [[nodiscard]] float zoom() {
            return detail::current_camera().zoom;
        }

        // The render point the world point @p p lands on, snapped as a picture's position is
        // (the pixel_snap policy): an area's corner, a world pixel's top-left. ENFORCE: a
        // camera, and a finite point through it.
        [[nodiscard]] render_pos corner(world_pos p) {
            return snap_pos(detail::projected(p), snapping());
        }

        // The centre of the world pixel whose top-left is @p p, at zoom @p z: where a line
        // through it runs.
        [[nodiscard]] render_pos centre(world_pos p, float z) {
            const render_pos c = corner(p);
            return {c.x + z * 0.5f, c.y + z * 0.5f};
        }

        // The render pixel a render_pos names for the centre of the world pixel @p p: where
        // a one-pixel call draws it.
        [[nodiscard]] render_pos named(world_pos p, float z) {
            const render_pos c = centre(p, z);
            return {c.x - 0.5f, c.y - 0.5f};
        }

        // A width of @p w world pixels at zoom @p z, in render pixels: at least one.
        [[nodiscard]] float width_at(float w, float z) noexcept {
            return std::max(w * z, 1.0f);
        }

        // ENFORCE: @p v, a width or a pattern's length, is positive and finite.
        void check_positive(float v, const char* what) {
            ENFORCE(std::isfinite(v) && v > 0.0f, what, "must be positive and finite:", v);
        }

        // ENFORCE: @p v, a radius or a size, is finite and not negative.
        void check_size(float v, const char* what) {
            ENFORCE(std::isfinite(v) && v >= 0.0f, what, "must be finite and not negative:", v);
        }

        // The pattern @p s on a line drawn at zoom @p z: the lengths it uses times the zoom, at
        // least one pixel so every pattern still ends, and its offset times the zoom.
        [[nodiscard]] line_style at_zoom(line_style s, float z) noexcept {
            if (s.pattern == line_pattern::dashed) {
                s.dash = std::max(s.dash * z, 1.0f);
                s.gap = std::max(s.gap * z, 1.0f);
            } else if (s.pattern == line_pattern::dotted) {
                s.spacing = std::max(s.spacing * z, 1.0f);
            } else {
                return s;
            }
            const float offset = s.offset * z;
            s.offset = std::isfinite(offset) ? offset : 0.0f;
            return s;
        }

        // The first point of @p through moved back along its first segment, and the last one
        // on along its last, by @p by pixels: flat ends that reach the outer edges of the end
        // world pixels, as a wide line's own flat ends reach its end pixels' edges.
        void reach_out(std::vector <render_pos>& through, float by) {
            const auto away = [&](std::size_t from, std::size_t towards) {
                const float dx = through[from].x - through[towards].x;
                const float dy = through[from].y - through[towards].y;
                const float length = std::hypot(dx, dy);
                if (length >= line_same_point) {
                    through[from] = {through[from].x + dx / length * by, through[from].y + dy / length * by};
                    return true;
                }
                return false;
            };
            for (std::size_t k = 1; k < through.size() && !away(0, k); ++k) {
            }
            const std::size_t last = through.size() - 1;
            for (std::size_t k = last; k-- > 0 && !away(last, k);) {
            }
        }

        // The polyline through the render points @p through, centres of world pixels at zoom
        // @p z, with @p p (its width already in render pixels) and the pattern @p style, in
        // @p c where @p p has no gradient. Flat ends reach out to the end world pixels' edges,
        // so a line and its dashes cover them; dots sit on the world pixels' centres, so a
        // dotted line keeps its points.
        void through_centres(std::vector <render_pos>& through, const line_params& p, closed shape, float z,
                             const color& c, const line_style& style) {
            if (shape == closed::no && p.ends == line_end::flat && style.pattern != line_pattern::dotted && z > 1.0f
                && through.size() >= 2) {
                reach_out(through, (z - 1.0f) * 0.5f);
            }
            draw_polyline_with(through, p, shape, c, style, line_points::centres);
        }

        // The polyline joining the world pixels @p points, with @p p, its width times the zoom
        // and at least one pixel, and the pattern @p style (already at the zoom).
        void world_polyline(std::span <const world_pos> points, const line_params& p, closed shape, float z,
                            const color& c, const line_style& style) {
            check_line_params(p);
            static std::vector <render_pos> through;
            through.clear();
            for (const world_pos& w : points) {
                through.push_back(centre(w, z));
            }
            line_params wide = p;
            wide.width = width_at(p.width, z);
            through_centres(through, wide, shape, z, c, style);
        }

        // The square of the world pixel @p p, at least one render pixel across.
        void world_square(world_pos p, float z, const color& c) {
            const float side = std::max(z, 1.0f);
            const render_pos m = centre(p, z);
            detail::draw_rect_fill(render_rect{m.x - side * 0.5f, m.y - side * 0.5f, side, side}, c);
        }

        // A one-pixel-wide world line from @p a to @p b, one world pixel wide past zoom 1,
        // with the pattern @p style (already at the zoom); one world pixel where they meet.
        // Up to zoom 1, @p thin draws it at the pixels named.
        template<typename Thin>
        void world_hairline(world_pos a, world_pos b, const color& c, const line_style& style, Thin thin) {
            const float z = zoom();
            if (z <= 1.0f) {
                thin(named(a, z), named(b, z));
                return;
            }
            const render_pos ca = centre(a, z);
            const render_pos cb = centre(b, z);
            if (std::hypot(cb.x - ca.x, cb.y - ca.y) < line_same_point) {
                world_square(a, z, c);
                return;
            }
            std::vector <render_pos> through{ca, cb};
            line_params p;
            p.width = z;
            through_centres(through, p, closed::no, z, c, style);
        }

        // The corners of the regular polygon of radius @p radius about @p m, enough of them
        // that its edges stay within a quarter pixel of the circle.
        [[nodiscard]] std::vector <render_pos> circle_points(render_pos m, float radius) {
            const double r = static_cast <double>(radius);
            const double step = r > 0.5 ? 2.0 * std::acos(1.0 - 0.25 / r) : std::numbers::pi / 6.0;
            const auto n = static_cast <int>(std::clamp(std::ceil(2.0 * std::numbers::pi / step), 12.0, 1024.0));
            std::vector <render_pos> points;
            points.reserve(static_cast <std::size_t>(n));
            for (int i = 0; i < n; ++i) {
                const double a = 2.0 * std::numbers::pi * static_cast <double>(i) / static_cast <double>(n);
                points.push_back({m.x + static_cast <float>(r * std::cos(a)),
                                  m.y + static_cast <float>(r * std::sin(a))});
            }
            return points;
        }

        // The disc a world circle of @p radius world pixels about the world pixel @p centre_at
        // fills at zoom @p z: out to the outer edges of the world pixels @p radius from the
        // centre one, (radius + ½) world pixels from its centre, as the render circle's pixels
        // reach (radius + ½) pixels from their centre one's.
        void world_disc(world_pos centre_at, float radius, float z, const color& c) {
            const float rho = (radius + 0.5f) * z;
            const auto points = circle_points(centre(centre_at, z), rho);
            fill_polygon(std::span <const render_pos>(points), c);
        }

        // The render rectangle the world bounds @p b cover.
        [[nodiscard]] render_rect covered(const world_bounds& b) {
            const render_pos lo = corner(b.min);
            const render_pos hi = corner(b.max);
            return {lo.x, lo.y, hi.x - lo.x, hi.y - lo.y};
        }

        // The pixels of @p part of the triangle with the corner world pixels @p corners, in
        // @p c. Up to zoom 1 the render triangle at the pixels the corners name. Past it the
        // triangle's world pixels, each a square zoom render pixels across, in one draw: the
        // corners in whole world pixels from the topmost, leftmost one, which sets the grid.
        void world_triangle(const std::array <world_pos, 3>& corners, triangle_part part, const color& c) {
            const float z = zoom();
            if (z <= 1.0f) {
                const render_pos a = named(corners[0], z);
                const render_pos b = named(corners[1], z);
                const render_pos d = named(corners[2], z);
                if (part == triangle_part::outline) {
                    detail::draw_triangle(a, b, d, c);
                } else {
                    detail::draw_triangle_fill(a, b, d, c);
                }
                return;
            }
            world_pos anchor = corners[0];
            for (const world_pos& p : corners) {
                ENFORCE(std::isfinite(p.x) && std::isfinite(p.y), "a triangle's corner is not finite:", p.x, p.y);
                if (p.y < anchor.y || (p.y == anchor.y && p.x < anchor.x)) {
                    anchor = p;
                }
            }
            if (!target_draws()) {
                return;
            }
            // The grid's origin is the grid point nearest the camera's target, so what the camera
            // shows is a few world pixels from it, whatever the coordinates.
            const camera& view = detail::current_camera();
            const double shift_x = std::round(static_cast <double>(view.target.x) - anchor.x);
            const double shift_y = std::round(static_cast <double>(view.target.y) - anchor.y);
            const double origin_x = anchor.x + shift_x;
            const double origin_y = anchor.y + shift_y;
            std::array <corner_pixel, 3> pixels{};
            for (std::size_t i = 0; i < corners.size(); ++i) {
                pixels[i] = {std::round(static_cast <double>(corners[i].x) - anchor.x) - shift_x,
                             std::round(static_cast <double>(corners[i].y) - anchor.y) - shift_y};
            }
            // The grid's pixels the camera shows, and one more around them for the rounding: the
            // target's size in world pixels about the target, which is within half a world pixel
            // of the origin. Far out, where the coordinates lose their low bits, the clamp keeps
            // the target an int; the rows stay the target's.
            const dim units = target_units();
            const double half_w = static_cast <double>(units.width) / (2.0 * z);
            const double half_h = static_cast <double>(units.height) / (2.0 * z);
            const int cx = static_cast <int>(std::clamp(std::round(view.target.x - origin_x), -1.0e9, 1.0e9));
            const int cy = static_cast <int>(std::clamp(std::round(view.target.y - origin_y), -1.0e9, 1.0e9));
            const int left = cx - static_cast <int>(std::ceil(half_w)) - 2;
            const int top = cy - static_cast <int>(std::ceil(half_h)) - 2;
            const int right = cx + static_cast <int>(std::ceil(half_w)) + 2;
            const int bottom = cy + static_cast <int>(std::ceil(half_h)) + 2;
            static std::vector <pixel_run> runs;
            static std::vector <sdlpp::rect <float>> squares;
            triangle_runs(pixels, part, rect{left, top, right - left + 1, bottom - top + 1}, runs);
            if (runs.empty()) {
                return;
            }
            squares.clear();
            for (const pixel_run& r : runs) {
                const render_pos lo = corner(world_pos{static_cast <float>(origin_x + r.first),
                                                       static_cast <float>(origin_y + r.y)});
                const render_pos hi = corner(world_pos{static_cast <float>(origin_x + (r.last + 1)),
                                                       static_cast <float>(origin_y + (r.y + 1))});
                squares.push_back({lo.x, lo.y, hi.x - lo.x, hi.y - lo.y});
            }
            DRAW_CHECK(draw_on_target(c, reads_line::no, [&](auto& r) { return fill_rects(r, squares); }));
        }
    }

    namespace detail {
        void draw_point(world_pos p) {
            draw_point(p, drawing::painter().draw_color);
        }

        void draw_point(world_pos p, const color& c) {
            world_square(p, zoom(), c);
        }

        void draw_line(world_pos a, world_pos b) {
            draw_line(a, b, drawing::painter().draw_color);
        }

        void draw_line(world_pos a, world_pos b, const color& c) {
            const line_style style = at_zoom(drawing::painter().line, zoom());
            world_hairline(a, b, c, style, [&](render_pos na, render_pos nb) {
                if (!target_draws()) {
                    return;
                }
                const bool snap = snapping();
                na = snap_pos(na, snap);
                nb = snap_pos(nb, snap);
                DRAW_CHECK(draw_on_target(c, style, [&](auto& r) {
                    return r.draw_line(sdlpp::point <float>{na.x, na.y}, sdlpp::point <float>{nb.x, nb.y});
                }));
            });
        }

        void draw_line_aa(world_pos a, world_pos b) {
            draw_line_aa(a, b, drawing::painter().draw_color);
        }

        void draw_line_aa(world_pos a, world_pos b, const color& c) {
            world_hairline(a, b, c, line_style::solid(), [&](render_pos na, render_pos nb) {
                draw_line_aa(na, nb, c);
            });
        }

        void draw_line_thick(world_pos a, world_pos b, float w) {
            draw_line_thick(a, b, w, drawing::painter().draw_color);
        }

        void draw_line_thick(world_pos a, world_pos b, float w, const color& c) {
            check_positive(w, "draw_line_thick: the width");
            const float z = zoom();
            const world_pos points[] = {a, b};
            world_polyline(points, round_stroke(w), closed::no, z, c, at_zoom(drawing::painter().line, z));
        }

        void draw_line_dashed(world_pos a, world_pos b, float dash, float gap) {
            draw_line_dashed(a, b, dash, gap, drawing::painter().draw_color);
        }

        void draw_line_dashed(world_pos a, world_pos b, float dash, float gap, const color& c) {
            check_positive(dash, "draw_line_dashed: the dash");
            check_positive(gap, "draw_line_dashed: the gap");
            const float z = zoom();
            const line_style style = line_style::dashed(std::max(dash * z, 1.0f), std::max(gap * z, 1.0f));
            world_hairline(a, b, c, style, [&](render_pos na, render_pos nb) {
                draw_line_dashed(na, nb, style.dash, style.gap, c);
            });
        }

        void draw_line_dotted(world_pos a, world_pos b, float spacing) {
            draw_line_dotted(a, b, spacing, drawing::painter().draw_color);
        }

        void draw_line_dotted(world_pos a, world_pos b, float spacing, const color& c) {
            check_positive(spacing, "draw_line_dotted: the spacing");
            const line_style style = line_style::dotted(std::max(spacing * zoom(), 1.0f));
            world_hairline(a, b, c, style, [&](render_pos na, render_pos nb) {
                draw_line_dotted(na, nb, style.spacing, c);
            });
        }

        void draw_arrow(world_pos from, world_pos to, float head_size, float head_angle, float thickness) {
            draw_arrow(from, to, head_size, head_angle, thickness, drawing::painter().draw_color);
        }

        void draw_arrow(world_pos from, world_pos to, float head_size, float head_angle, float thickness,
                        const color& c) {
            check_size(head_size, "draw_arrow: the head size");
            check_positive(thickness, "draw_arrow: the thickness");
            const float z = zoom();
            const line_style style = at_zoom(drawing::painter().line, z);
            if (const float w = width_at(thickness, z); w > 1.0f) {
                // Wide strokes through the end pixels' centres, as draw_line_thick's.
                const render_pos f = centre(from, z);
                const render_pos t = centre(to, z);
                std::vector <render_pos> stroke{f, t};
                through_centres(stroke, round_stroke(w), closed::no, z, c, style);
                if (const auto head = arrow_head(f, t, head_size * z, head_angle)) {
                    for (const render_pos& end : *head) {
                        stroke = {t, end};
                        through_centres(stroke, round_stroke(w), closed::no, z, c, style);
                    }
                }
                return;
            }
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            const render_pos f = snap_pos(named(from, z), snap);
            const render_pos t = snap_pos(named(to, z), snap);
            DRAW_CHECK(draw_on_target(c, style, [&](auto& r) {
                return r.draw_arrow(sdlpp::point <float>{f.x, f.y}, sdlpp::point <float>{t.x, t.y}, head_size * z,
                                    head_angle, 1.0f);
            }));
        }

        void draw_cross(world_pos centre_at, float size, float thickness) {
            draw_cross(centre_at, size, thickness, drawing::painter().draw_color);
        }

        void draw_cross(world_pos centre_at, float size, float thickness, const color& c) {
            check_size(size, "draw_cross: the size");
            check_positive(thickness, "draw_cross: the thickness");
            const float z = zoom();
            const line_style style = at_zoom(drawing::painter().line, z);
            if (const float w = width_at(thickness, z); w > 1.0f) {
                // Wide diagonals through the centre pixel's centre, as draw_arrow's strokes.
                const render_pos m = centre(centre_at, z);
                const float h = size * z / 2.0f;
                std::vector <render_pos> stroke{{m.x - h, m.y - h}, {m.x + h, m.y + h}};
                through_centres(stroke, round_stroke(w), closed::no, z, c, style);
                stroke = {{m.x - h, m.y + h}, {m.x + h, m.y - h}};
                through_centres(stroke, round_stroke(w), closed::no, z, c, style);
                return;
            }
            if (!target_draws()) {
                return;
            }
            const render_pos m = snap_pos(named(centre_at, z), snapping());
            DRAW_CHECK(draw_on_target(c, style, [&](auto& r) {
                return r.draw_cross(sdlpp::point <float>{m.x, m.y}, size * z, 1.0f);
            }));
        }

        void draw_rect(const world_bounds& b) {
            draw_rect(b, drawing::painter().draw_color);
        }

        // The border one world pixel wide inside @p b: the render outline up to zoom 1, a ring
        // as wide as the zoom past it, all of it where the ring would cover it.
        void draw_rect(const world_bounds& b, const color& c) {
            const float z = zoom();
            const render_rect r = covered(b);
            if (!(r.w > 0.0f) || !(r.h > 0.0f)) {
                return;
            }
            if (z <= 1.0f) {
                draw_rect(r, c);
                return;
            }
            if (r.w <= 2.0f * z || r.h <= 2.0f * z) {
                draw_rect_fill(r, c);
                return;
            }
            const float h = z * 0.5f;
            std::vector <render_pos> ring{{r.x + h, r.y + h}, {r.x + r.w - h, r.y + h},
                                          {r.x + r.w - h, r.y + r.h - h}, {r.x + h, r.y + r.h - h}};
            line_params p;
            p.width = z;
            draw_polyline_with(ring, p, closed::yes, c, line_style::solid(), line_points::centres);
        }

        void draw_rect_fill(const world_bounds& b) {
            draw_rect_fill(b, drawing::painter().draw_color);
        }

        void draw_rect_fill(const world_bounds& b, const color& c) {
            const render_rect r = covered(b);
            if (!(r.w > 0.0f) || !(r.h > 0.0f)) {
                return;
            }
            draw_rect_fill(r, c);
        }

        void draw_circle(world_pos centre_at, float radius) {
            draw_circle(centre_at, radius, drawing::painter().draw_color);
        }

        // The ring one world pixel wide at @p radius world pixels: the render circle up to zoom
        // 1, a closed line as wide as the zoom past it, the disc where the ring covers it.
        void draw_circle(world_pos centre_at, float radius, const color& c) {
            check_size(radius, "draw_circle: the radius");
            const float z = zoom();
            if (z <= 1.0f) {
                draw_circle(named(centre_at, z), radius * z, c);
                return;
            }
            const float r = radius * z;
            if (r <= z * 0.5f) {
                world_disc(centre_at, radius, z, c);
                return;
            }
            auto ring = circle_points(centre(centre_at, z), r);
            line_params p;
            p.width = z;
            draw_polyline_with(ring, p, closed::yes, c, line_style::solid(), line_points::centres);
        }

        void draw_circle_fill(world_pos centre_at, float radius) {
            draw_circle_fill(centre_at, radius, drawing::painter().draw_color);
        }

        void draw_circle_fill(world_pos centre_at, float radius, const color& c) {
            check_size(radius, "draw_circle_fill: the radius");
            const float z = zoom();
            if (z <= 1.0f) {
                draw_circle_fill(named(centre_at, z), radius * z, c);
                return;
            }
            world_disc(centre_at, radius, z, c);
        }

        void draw_triangle(world_pos p1, world_pos p2, world_pos p3) {
            draw_triangle(p1, p2, p3, drawing::painter().draw_color);
        }

        void draw_triangle(world_pos p1, world_pos p2, world_pos p3, const color& c) {
            world_triangle({p1, p2, p3}, triangle_part::outline, c);
        }

        void draw_triangle_fill(world_pos p1, world_pos p2, world_pos p3) {
            draw_triangle_fill(p1, p2, p3, drawing::painter().draw_color);
        }

        void draw_triangle_fill(world_pos p1, world_pos p2, world_pos p3, const color& c) {
            world_triangle({p1, p2, p3}, triangle_part::fill, c);
        }

        void draw_line(world_pos a, world_pos b, const line_params& p) {
            const float z = zoom();
            const world_pos points[] = {a, b};
            world_polyline(points, p, closed::no, z, drawing::painter().draw_color,
                           at_zoom(drawing::painter().line, z));
        }

        // Along the border world pixels of @p b, as draw_rect(rect, line_params) goes along the
        // border pixels of its rectangle.
        void draw_rect(const world_bounds& b, const line_params& p) {
            check_line_params(p);
            const float z = zoom();
            const render_rect r = covered(b);
            if (!(r.w > 0.0f) || !(r.h > 0.0f)) {
                return;
            }
            const float h = z * 0.5f;
            const float x0 = r.x + h;
            const float y0 = r.y + h;
            const float x1 = std::max(r.x + r.w - h, x0);
            const float y1 = std::max(r.y + r.h - h, y0);
            line_params wide = p;
            wide.width = width_at(p.width, z);
            const line_style style = at_zoom(drawing::painter().line, z);
            const color& c = drawing::painter().draw_color;
            if (x1 - x0 < line_same_point || y1 - y0 < line_same_point) {
                // One world pixel across: the line along it, ending where the bounds do.
                wide.ends = line_end::flat;
                std::vector <render_pos> along{{x0, y0}, {x1, y1}};
                through_centres(along, wide, closed::no, z, c, style);
                return;
            }
            std::vector <render_pos> ring{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
            draw_polyline_with(ring, wide, closed::yes, c, style, line_points::centres);
        }

    }

    void draw_polyline(std::span <const world_pos> points, const line_params& p, closed shape) {
        const float z = zoom();
        world_polyline(points, p, shape, z, painter().draw_color, at_zoom(painter().line, z));
    }

    void fill_polygon(std::span <const world_pos> points) {
        fill_polygon(points, painter().draw_color);
    }

    // An area's corners: where they land, as the bounds' do.
    void fill_polygon(std::span <const world_pos> points, const color& c) {
        static std::vector <render_pos> corners;
        corners.clear();
        for (const world_pos& p : points) {
            corners.push_back(corner(p));
        }
        fill_polygon(std::span <const render_pos>(corners), c);
    }
}
