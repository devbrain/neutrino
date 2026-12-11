//
// Created by igor on 10/12/2026.
//

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

#include <failsafe/enforce.hh>

#include <neutrino/video/painter/draw_curves.hh>
#include <neutrino/video/painter/draw_geometry.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/texture/texture.hh>

#include "ui/ui_draw.hh"
#include "ui/ui_fonts.hh"
#include "ui/ui_images.hh"
#include "ui/ui_state.hh"
#include "video/painter/layer_stack.hh"

namespace neutrino::detail {
    namespace {
        [[nodiscard]] color color_of(struct nk_color c) noexcept {
            return color{c.r, c.g, c.b, c.a};
        }

        [[nodiscard]] float degrees(float radians) noexcept {
            return radians * 180.0f / std::numbers::pi_v <float>;
        }

        /// Nuklear's frame, command by command, on the painter.
        class frame_walk {
            public:
                explicit frame_walk(const ui_state& ui)
                    : m_ui(ui),
                      m_s(ui.scale()) {
                }

                void draw(const nk_command& cmd) {
                    switch (cmd.type) {
                        case NK_COMMAND_NOP:
                        case NK_COMMAND_CUSTOM: // (draw_in draws images; Nuklear's callbacks are no host's)
                            return;
                        case NK_COMMAND_SCISSOR: return scissor(as <nk_command_scissor>(cmd));
                        case NK_COMMAND_LINE: return line(as <nk_command_line>(cmd));
                        case NK_COMMAND_CURVE: return curve(as <nk_command_curve>(cmd));
                        case NK_COMMAND_RECT: return stroke_rect(as <nk_command_rect>(cmd));
                        case NK_COMMAND_RECT_FILLED: return fill_rect(as <nk_command_rect_filled>(cmd));
                        case NK_COMMAND_RECT_MULTI_COLOR: return gradient(as <nk_command_rect_multi_color>(cmd));
                        case NK_COMMAND_CIRCLE: return stroke_circle(as <nk_command_circle>(cmd));
                        case NK_COMMAND_CIRCLE_FILLED: return fill_circle(as <nk_command_circle_filled>(cmd));
                        case NK_COMMAND_ARC: return stroke_arc(as <nk_command_arc>(cmd));
                        case NK_COMMAND_ARC_FILLED: return fill_arc(as <nk_command_arc_filled>(cmd));
                        case NK_COMMAND_TRIANGLE: return stroke_triangle(as <nk_command_triangle>(cmd));
                        case NK_COMMAND_TRIANGLE_FILLED: return fill_triangle(as <nk_command_triangle_filled>(cmd));
                        case NK_COMMAND_POLYGON: return stroke_points(as <nk_command_polygon>(cmd), closed::yes);
                        case NK_COMMAND_POLYGON_FILLED: return fill_points(as <nk_command_polygon_filled>(cmd));
                        case NK_COMMAND_POLYLINE: return stroke_points(as <nk_command_polyline>(cmd), closed::no);
                        case NK_COMMAND_TEXT: return text(as <nk_command_text>(cmd));
                        case NK_COMMAND_IMAGE: return image(as <nk_command_image>(cmd));
                    }
                }

            private:
                template<typename T>
                [[nodiscard]] static const T& as(const nk_command& cmd) noexcept {
                    return reinterpret_cast <const T&>(cmd);
                }

                /// A point between units, as fills take it: an edge.
                [[nodiscard]] render_pos edge(float x, float y) const noexcept {
                    return {x * m_s, y * m_s};
                }

                /// The unit (x, y), as strokes take it: draw_polyline runs through (p + 0.5),
                /// so the line runs through the unit's centre.
                [[nodiscard]] render_pos unit(float x, float y) const noexcept {
                    return {(x + 0.5f) * m_s - 0.5f, (y + 0.5f) * m_s - 0.5f};
                }

                /// A point already at a unit's centre, as a stroke's point.
                [[nodiscard]] static render_pos centred(render_pos p) noexcept {
                    return {p.x - 0.5f, p.y - 0.5f};
                }

                [[nodiscard]] line_params stroke(unsigned short thickness) const {
                    line_params p;
                    p.width = static_cast <float>(thickness) * m_s;
                    p.ends = line_end::extended;   // to the outer edges of the end units, at any scale
                    p.corners = line_corner::sharp;
                    return p;
                }

                void polyline(std::span <const render_pos> points, unsigned short thickness, struct nk_color c,
                              closed shape) const {
                    if (thickness == 0 || points.size() < 2) {
                        return;
                    }
                    set_draw_color(color_of(c));
                    draw_polyline(points, stroke(thickness), shape);
                }

                void scissor(const nk_command_scissor& c) {
                    m_clip.reset();
                    painter_state s = m_base;
                    const int x = static_cast <int>(std::floor(static_cast <float>(c.x) * m_s));
                    const int y = static_cast <int>(std::floor(static_cast <float>(c.y) * m_s));
                    const int right = static_cast <int>(std::ceil(static_cast <float>(c.x + c.w) * m_s));
                    const int bottom = static_cast <int>(std::ceil(static_cast <float>(c.y + c.h) * m_s));
                    s.clip = rect{x, y, std::max(right - x, 0), std::max(bottom - y, 0)};
                    m_clip.emplace(scoped_state(s));
                }

                void line(const nk_command_line& c) const {
                    if (c.begin.x == c.end.x && c.begin.y == c.end.y) {
                        return;
                    }
                    const std::array <render_pos, 2> points{unit(c.begin.x, c.begin.y), unit(c.end.x, c.end.y)};
                    polyline(points, c.line_thickness, c.color, closed::no);
                }

                void curve(const nk_command_curve& c) const {
                    const auto points = cubic_bezier(unit(c.begin.x, c.begin.y), unit(c.ctrl[0].x, c.ctrl[0].y),
                                                     unit(c.ctrl[1].x, c.ctrl[1].y), unit(c.end.x, c.end.y));
                    polyline(points, c.line_thickness, c.color, closed::no);
                }

                /// The outline of a rectangle with corners rounded by @p radius, its points
                /// clockwise from the top-left: edges for a fill, or (@p as_stroke) shifted for
                /// draw_polyline.
                [[nodiscard]] static std::vector <render_pos> rounded(float left, float top, float right, float bottom,
                                                                     float radius, bool as_stroke) {
                    std::vector <render_pos> points;
                    const float r = std::min({radius, (right - left) / 2.0f, (bottom - top) / 2.0f});
                    if (r <= 0.0f) {
                        points = {{left, top}, {right, top}, {right, bottom}, {left, bottom}};
                    } else {
                        const auto corner = [&](float cx, float cy, float from) {
                            const auto a = arc(render_pos{cx, cy}, r, from, from + 90.0f);
                            points.insert(points.end(), a.begin(), a.end());
                        };
                        corner(left + r, top + r, 180.0f);
                        corner(right - r, top + r, 270.0f);
                        corner(right - r, bottom - r, 0.0f);
                        corner(left + r, bottom - r, 90.0f);
                    }
                    if (as_stroke) {
                        for (auto& p : points) {
                            p = centred(p);
                        }
                    }
                    return points;
                }

                void stroke_rect(const nk_command_rect& c) const {
                    if (c.line_thickness == 0 || c.w == 0 || c.h == 0) {
                        return;
                    }
                    // The border inside the rectangle: its centre line half its width in.
                    const float half = static_cast <float>(c.line_thickness) * m_s / 2.0f;
                    const render_pos a = edge(c.x, c.y);
                    const render_pos b = edge(static_cast <float>(c.x + c.w), static_cast <float>(c.y + c.h));
                    if (b.x - a.x <= 2.0f * half || b.y - a.y <= 2.0f * half) {
                        // A border as wide as the rectangle covers it.
                        const auto points = rounded(a.x, a.y, b.x, b.y, static_cast <float>(c.rounding) * m_s, false);
                        fill_polygon(points, color_of(c.color));
                        return;
                    }
                    const auto points = rounded(a.x + half, a.y + half, b.x - half, b.y - half,
                                                std::max(static_cast <float>(c.rounding) * m_s - half, 0.0f), true);
                    polyline(points, c.line_thickness, c.color, closed::yes);
                }

                void fill_rect(const nk_command_rect_filled& c) const {
                    if (c.w == 0 || c.h == 0) {
                        return;
                    }
                    const render_pos a = edge(c.x, c.y);
                    const render_pos b = edge(static_cast <float>(c.x + c.w), static_cast <float>(c.y + c.h));
                    fill_polygon(rounded(a.x, a.y, b.x, b.y, static_cast <float>(c.rounding) * m_s, false),
                                 color_of(c.color));
                }

                void gradient(const nk_command_rect_multi_color& c) const {
                    if (c.w == 0 || c.h == 0) {
                        return;
                    }
                    // Nuklear's corners: left the top-left's, top the top-right's, right the
                    // bottom-right's, bottom the bottom-left's.
                    const render_pos a = edge(c.x, c.y);
                    const render_pos b = edge(static_cast <float>(c.x + c.w), static_cast <float>(c.y + c.h));
                    const std::array <vertex, 4> corners{
                        vertex{a, color_of(c.left), {}}, vertex{{b.x, a.y}, color_of(c.top), {}},
                        vertex{b, color_of(c.right), {}}, vertex{{a.x, b.y}, color_of(c.bottom), {}}
                    };
                    static constexpr std::array <int, 6> quad{0, 1, 2, 0, 2, 3};
                    draw_geometry(corners, quad);
                }

                void stroke_circle(const nk_command_circle& c) const {
                    // Inside its box, as a rectangle's border.
                    const float t = static_cast <float>(c.line_thickness);
                    const float rx = (static_cast <float>(c.w) - t) * m_s / 2.0f;
                    const float ry = (static_cast <float>(c.h) - t) * m_s / 2.0f;
                    if (c.line_thickness == 0 || rx <= 0.0f || ry <= 0.0f) {
                        return;
                    }
                    const render_pos centre = edge(static_cast <float>(c.x) + static_cast <float>(c.w) / 2.0f,
                                                   static_cast <float>(c.y) + static_cast <float>(c.h) / 2.0f);
                    polyline(ellipse(centred(centre), rx, ry), c.line_thickness, c.color, closed::yes);
                }

                void fill_circle(const nk_command_circle_filled& c) const {
                    if (c.w == 0 || c.h == 0) {
                        return;
                    }
                    const render_pos centre = edge(static_cast <float>(c.x) + static_cast <float>(c.w) / 2.0f,
                                                   static_cast <float>(c.y) + static_cast <float>(c.h) / 2.0f);
                    fill_polygon(ellipse(centre, static_cast <float>(c.w) * m_s / 2.0f,
                                         static_cast <float>(c.h) * m_s / 2.0f), color_of(c.color));
                }

                /// A pie: the centre, then the arc (Nuklear strokes an arc closed through its
                /// centre, as nk_convert does).
                [[nodiscard]] static std::vector <render_pos> pie(render_pos centre, float radius, const float (&a)[2]) {
                    std::vector <render_pos> points{centre};
                    const auto curve = arc(centre, radius, degrees(a[0]), degrees(a[1]));
                    points.insert(points.end(), curve.begin(), curve.end());
                    return points;
                }

                /**
                 * The outline of the pie round @p centre (pie()), moved @p d in on every side:
                 * the curve and both radii. A line 2 @p d wide along it covers the pie's edge
                 * and stays inside. Empty when nothing of the pie is further in than @p d.
                 */
                [[nodiscard]] static std::vector <render_pos> inset_pie(render_pos centre, float radius, float d,
                                                                        const float (&a)[2]) {
                    constexpr float pi = std::numbers::pi_v <float>;
                    const float rho = radius - d;    // the curve's radius
                    if (rho <= d) {
                        return {};
                    }
                    const float sweep = a[1] - a[0];
                    const float theta = std::abs(sweep);
                    if (theta >= 2.0f * pi) {
                        // A whole turn: a disc, with the radius Nuklear draws through it, inside
                        // the disc on both sides
                        return pie(centre, rho, a);
                    }
                    // Where each radius's line, moved d in, meets the curve
                    const float s = sweep > 0.0f ? 1.0f : -1.0f;
                    const float delta = std::asin(d / rho);
                    if (2.0f * delta >= theta) {
                        return {};
                    }
                    std::vector <render_pos> points;
                    if (theta <= pi) {
                        // A corner at the centre: the two lines meet on its bisector
                        const float bisector = a[0] + sweep / 2.0f;
                        const float distance = d / std::sin(theta / 2.0f);
                        points.push_back(render_pos{centre.x + distance * std::cos(bisector),
                                                    centre.y + distance * std::sin(bisector)});
                    } else {
                        // A notch at the centre: the outline goes round it at d, from the second
                        // line's foot to the first's
                        const auto round = arc(centre, d, degrees(a[1] - s * pi / 2.0f), degrees(a[0] + s * pi / 2.0f));
                        points.insert(points.end(), round.begin(), round.end());
                    }
                    const auto curve = arc(centre, rho, degrees(a[0] + s * delta), degrees(a[1] - s * delta));
                    points.insert(points.end(), curve.begin(), curve.end());
                    return points;
                }

                void stroke_arc(const nk_command_arc& c) const {
                    // Inside the pie fill_arc fills, as a circle's border lies inside the circle:
                    // the line runs half its width in from the curve and from both radii (the
                    // curve, as a circle's, within the curves' tolerance). A border as thick as
                    // the pie fills it.
                    if (c.line_thickness == 0 || c.r == 0 || c.a[0] == c.a[1]) {
                        return;
                    }
                    const float d = static_cast <float>(c.line_thickness) * m_s / 2.0f;
                    const auto points = inset_pie(centred(edge(c.cx, c.cy)), static_cast <float>(c.r) * m_s, d, c.a);
                    if (points.empty()) {
                        fill_pie(edge(c.cx, c.cy), static_cast <float>(c.r) * m_s, c.a, c.color);
                        return;
                    }
                    polyline(points, c.line_thickness, c.color, closed::yes);
                }

                /// The pie fill_arc fills; a whole turn, or more, is the disc (its pie would
                /// close on itself).
                void fill_pie(render_pos centre, float radius, const float (&a)[2], struct nk_color c) const {
                    if (std::abs(a[1] - a[0]) >= 2.0f * std::numbers::pi_v <float>) {
                        fill_polygon(ellipse(centre, radius, radius), color_of(c));
                        return;
                    }
                    fill_polygon(pie(centre, radius, a), color_of(c));
                }

                void fill_arc(const nk_command_arc_filled& c) const {
                    if (c.r == 0) {
                        return;
                    }
                    fill_pie(edge(c.cx, c.cy), static_cast <float>(c.r) * m_s, c.a, c.color);
                }

                // A stroked triangle's or polygon's points name units, as a line's do: the
                // stroke runs through their centres, where a fill's outline runs through the
                // same points' edges.
                void stroke_triangle(const nk_command_triangle& c) const {
                    const std::array <render_pos, 3> points{unit(c.a.x, c.a.y), unit(c.b.x, c.b.y), unit(c.c.x, c.c.y)};
                    polyline(points, c.line_thickness, c.color, closed::yes);
                }

                void fill_triangle(const nk_command_triangle_filled& c) const {
                    const std::array <render_pos, 3> points{edge(c.a.x, c.a.y), edge(c.b.x, c.b.y), edge(c.c.x, c.c.y)};
                    fill_polygon(points, color_of(c.color));
                }

                template<typename Command>
                void stroke_points(const Command& c, closed shape) const {
                    std::vector <render_pos> points;
                    points.reserve(c.point_count);
                    for (unsigned short i = 0; i < c.point_count; ++i) {
                        points.push_back(unit(c.points[i].x, c.points[i].y));
                    }
                    polyline(points, c.line_thickness, c.color, shape);
                }

                void fill_points(const nk_command_polygon_filled& c) const {
                    std::vector <render_pos> points;
                    points.reserve(c.point_count);
                    for (unsigned short i = 0; i < c.point_count; ++i) {
                        points.push_back(edge(c.points[i].x, c.points[i].y));
                    }
                    fill_polygon(points, color_of(c.color));
                }

                void text(const nk_command_text& c) const {
                    if (c.length <= 0) {
                        return;
                    }
                    const ui_font* font = require_ui_fonts().font_of(c.font);
                    ENFORCE(font != nullptr, "a UI text's font is not one of neutrino's: give fonts as to_nk_font(ui_font)");
                    text_params params = font->params;
                    params.color = color_of(c.foreground);
                    params.align = text_align::left;
                    params.scale = font->params.scale * m_s;
                    params.line_spacing = 0;
                    const point at{static_cast <int>(std::lround(static_cast <float>(c.x) * m_s)),
                                   static_cast <int>(std::lround(static_cast <float>(c.y) * m_s))};
                    (void) draw_text(at, std::string_view(c.string, static_cast <std::size_t>(c.length)), font->font,
                                     params);
                }

                void image(const nk_command_image& c) const {
                    if (c.w == 0 || c.h == 0) {
                        return;
                    }
                    const struct nk_image& img = c.img;
                    const int id = img.handle.id;
                    // The region shown, in the image's units; all four zero (none given, as
                    // nk_image_is_subimage reads it): all of it.
                    const bool part = img.region[0] != 0 || img.region[1] != 0 || img.region[2] != 0 ||
                                      img.region[3] != 0;
                    const float rx = part ? img.region[0] : 0.0f;
                    const float ry = part ? img.region[1] : 0.0f;
                    const float rw = part ? img.region[2] : static_cast <float>(img.w);
                    const float rh = part ? img.region[3] : static_cast <float>(img.h);
                    if (img.w == 0 || img.h == 0 || rw == 0 || rh == 0) {
                        return;                          // an empty region: a nine-slice's empty middle
                    }
                    const render_pos a = edge(c.x, c.y);
                    const render_pos b = edge(static_cast <float>(c.x + c.w), static_cast <float>(c.y + c.h));
                    const color tint = color_of(c.col);
                    const auto quad_of = [&](float u0, float v0, float u1, float v1) {
                        return std::array <vertex, 4>{
                            vertex{a, tint, {u0, v0}}, vertex{{b.x, a.y}, tint, {u1, v0}},
                            vertex{b, tint, {u1, v1}}, vertex{{a.x, b.y}, tint, {u0, v1}}
                        };
                    };
                    static constexpr std::array <int, 6> quad{0, 1, 2, 0, 2, 3};
                    const float w = img.w;
                    const float h = img.h;

                    if (id < 0) {
                        if (const texture* t = m_ui.drawn_in(id)) {
                            draw_geometry(quad_of(rx / w, ry / h, (rx + rw) / w, (ry + rh) / h), quad, *t);
                        }
                        return;
                    }
                    const ui_images::image* what = require_ui_images().find(id);
                    ENFORCE(what != nullptr, "a UI image is not one of neutrino's: give images as to_nk_image()");
                    if (const auto* picture = std::get_if <atlas_address>(what)) {
                        draw_geometry(quad_of(rx / w, ry / h, (rx + rw) / w, (ry + rh) / h), quad, *picture);
                        return;
                    }
                    const layer_id lid = std::get <layer_id>(*what);
                    // As the compositor: an every-frame layer not pushed this frame, or an
                    // on-demand one waiting for its redraw, has nothing to show.
                    const texture* t = m_ui.layers().has_content(lid) ? m_ui.layers().target(lid) : nullptr;
                    if (t == nullptr) {
                        return;
                    }
                    // The image's units are the layer's; its texture may be the target's pixels.
                    const auto on_texture = m_ui.layers().texture_part(lid, {rx, ry, rw, rh});
                    const dim size = t->size();
                    const auto tw = static_cast <float>(size.width);
                    const auto th = static_cast <float>(size.height);
                    draw_geometry(quad_of(on_texture.x / tw, on_texture.y / th, (on_texture.x + on_texture.w) / tw,
                                          (on_texture.y + on_texture.h) / th), quad, *t);
                }

                const ui_state& m_ui;
                float m_s;
                painter_state m_base{};                  ///< the UI's own: none of the scene's
                std::optional <painter_state_scope> m_clip;
        };
    }

    void draw_frame(nk_context& ctx, const ui_state& ui) {
        WITH_STATE(painter_state{}) {
            // Inside the frame's state: the scissors' states end first, as they were pushed last.
            frame_walk walk(ui);
            const struct nk_command* cmd = nullptr;
            nk_foreach(cmd, &ctx) {
                walk.draw(*cmd);
            }
        }
    }
}
