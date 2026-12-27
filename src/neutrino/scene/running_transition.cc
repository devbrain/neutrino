//
// Created by igor on 16/12/2026.
//

#include "scene/running_transition.hh"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

#include <failsafe/enforce.hh>

#include <neutrino/video/device.hh>
#include <neutrino/video/painter/layer_style.hh>
#include <neutrino/video/texture/texture.hh>

#include "video/draw_failures.hh"
#include "video/painter/draw_common.hh"
#include "video/texture/texture_allocator.hh"

namespace neutrino::detail {
    namespace {
        // A position along one axis of a target, in pixels, of render units @p at: where
        // @p m puts the render area, @p units render units over @p size pixels from @p from.
        // Multiplied before divided, so the area's own edges come out exact: they often lie
        // on a half pixel, where a rounding error would move the pixel edge.
        struct axis {
            double from;
            double size;
            double units;

            [[nodiscard]] double at(double u) const noexcept {
                return from + u * size / units;
            }

            [[nodiscard]] double length(double u) const noexcept {
                return u * size / units;
            }
        };

        [[nodiscard]] axis x_of(const pixel_mapping& m) noexcept {
            return {m.area.x, m.area.w, static_cast <double>(m.units.width)};
        }

        [[nodiscard]] axis y_of(const pixel_mapping& m) noexcept {
            return {m.area.y, m.area.h, static_cast <double>(m.units.height)};
        }

        // The edge between the pixels a rectangle edge at pixel position @p at leaves out and
        // those it takes: a pixel is in a rectangle when its centre is, its top-left edges
        // included.
        [[nodiscard]] double pixel_edge(double at) noexcept {
            return std::ceil(at - 0.5);
        }

        // @p v as an int, cut to the int range, so a part far outside stays outside.
        [[nodiscard]] int saturated(double v) noexcept {
            if (std::isnan(v)) {
                return 0;
            }
            constexpr double lowest = std::numeric_limits <int>::min();
            constexpr double highest = std::numeric_limits <int>::max();
            return static_cast <int>(v < lowest ? lowest : v > highest ? highest : v);
        }

        [[nodiscard]] bool finite(const render_rect& r) noexcept {
            return std::isfinite(r.x) && std::isfinite(r.y) && std::isfinite(r.w) && std::isfinite(r.h);
        }

        // A rectangle of pixels by its edges, in double: one far outside does not wrap.
        struct pixel_box {
            double x0, y0, x1, y1;

            [[nodiscard]] bool empty() const noexcept {
                return !(x1 > x0 && y1 > y0);
            }

            [[nodiscard]] rect to_rect() const noexcept {
                return rect{saturated(x0), saturated(y0), saturated(x1 - x0), saturated(y1 - y0)};
            }
        };

        // The pixels whose centres are in @p r, in the target @p m maps render units onto.
        [[nodiscard]] pixel_box pixels_in(const render_rect& r, const pixel_mapping& m) noexcept {
            const axis x = x_of(m);
            const axis y = y_of(m);
            return {pixel_edge(x.at(r.x)), pixel_edge(y.at(r.y)),
                    pixel_edge(x.at(static_cast <double>(r.x) + r.w)),
                    pixel_edge(y.at(static_cast <double>(r.y) + r.h))};
        }

        // @p part of @p area, in the render units the old picture was taken in: the same
        // unless the render size changed since, when the picture is stretched over area.
        [[nodiscard]] render_rect in_taken_units(const render_rect& part, const render_rect& area,
                                                 const pixel_mapping& taken) noexcept {
            render_rect r = part;
            const auto w = static_cast <float>(taken.units.width);
            const auto h = static_cast <float>(taken.units.height);
            if (area.w != w && area.w > 0.0f) {
                const double k = static_cast <double>(w) / area.w;
                r.x = static_cast <float>(r.x * k);
                r.w = static_cast <float>(r.w * k);
            }
            if (area.h != h && area.h > 0.0f) {
                const double k = static_cast <double>(h) / area.h;
                r.y = static_cast <float>(r.y * k);
                r.h = static_cast <float>(r.h * k);
            }
            return r;
        }

        // An edge at pixel position @p at, moved onto the area's edge, @p from or @p to, when it
        // lies less than half a pixel outside it: such an edge takes no pixel outside, also
        // where the area's edge lies on a pixel's centre and the next pixel starts at once.
        [[nodiscard]] double onto_area(double at, double from, double to) noexcept {
            if (at < from && at > from - 0.5) {
                return from;
            }
            if (at > to && at < to + 0.5) {
                return to;
            }
            return at;
        }

        // @p part of @p area in the old picture's pixels: the window pixels whose centres are
        // in it, from the picture's origin. An edge less than half a pixel outside the area
        // is taken on the area's edge.
        [[nodiscard]] pixel_box picture_pixels(const old_picture& p, const render_rect& area,
                                               const render_rect& part) noexcept {
            const render_rect r = in_taken_units(part, area, p.taken);
            const axis x = x_of(p.taken);
            const axis y = y_of(p.taken);
            const double x0 = x.at(0.0);
            const double x1 = x.at(x.units);
            const double y0 = y.at(0.0);
            const double y1 = y.at(y.units);
            return {pixel_edge(onto_area(x.at(r.x), x0, x1)) - p.origin.x,
                    pixel_edge(onto_area(y.at(r.y), y0, y1)) - p.origin.y,
                    pixel_edge(onto_area(x.at(static_cast <double>(r.x) + r.w), x0, x1)) - p.origin.x,
                    pixel_edge(onto_area(y.at(static_cast <double>(r.y) + r.h), y0, y1)) - p.origin.y};
        }

        // Keeps a draw in pixel space under @p now to the pixels of the render area, as the
        // logical presentation keeps every other draw, and to the painter's clip @p clip, in
        // render units, on the same pixels. Set while a pixel_space lives, which puts the
        // target's clip back. False when that leaves no pixel to draw on.
        [[nodiscard]] bool keep_to_area(sdlpp::renderer& r, const std::optional <rect>& clip, // sdlpp-ok: internal
                                        const pixel_mapping& now) {
            pixel_box box = pixels_in(render_rect{0.0f, 0.0f, static_cast <float>(now.units.width),
                                                  static_cast <float>(now.units.height)}, now);
            if (clip) {
                const pixel_box c = pixels_in(render_rect{static_cast <float>(clip->x), static_cast <float>(clip->y),
                                                          static_cast <float>(clip->w), static_cast <float>(clip->h)},
                                              now);
                box = {std::max(box.x0, c.x0), std::max(box.y0, c.y0), std::min(box.x1, c.x1), std::min(box.y1, c.y1)};
            }
            if (box.empty()) {
                return false;
            }
            if (!r.set_clip_rect(box.to_rect())) {
                count_draw_failure();
            }
            return true;
        }

        // One axis of a draw_old: the old pixels [src0, src1) drawn and the target's pixels
        // [to0, to1) they land on.
        struct drawn_axis {
            double src0, src1, to0, to1;
        };

        // One axis of a draw_old of the part at @p p, @p length long, in the units @p t maps
        // (the picture's, taken), whose pixels in the picture are [@p src0, @p src1), onto
        // @p d, @p dst_length long, in the units @p n maps (the target's now). The picture
        // starts at pixel @p origin of the taken target and is @p size pixels long, of which
        // the window showed [@p shown0, @p shown1): only the target's pixels that take one of
        // those are drawn.
        [[nodiscard]] drawn_axis draw_axis(const axis& t, const axis& n, double origin, double size,
                                           double p, double length, double src0, double src1,
                                           double d, double dst_length, double shown0, double shown1) noexcept {
            if (n.length(dst_length) == t.length(length)) {
                // At its own size: moved by whole pixels, the pixels kept, so parts moved
                // together still meet.
                const double to0 = src0 + origin + pixel_edge(n.at(d) - t.at(p));
                const double from = std::max(src0, shown0);
                const double to = std::min(src1, shown1);
                if (!(to > from)) {
                    return {0.0, 0.0, 0.0, 0.0};
                }
                return {from, to, to0 + (from - src0), to0 + (to - src0)};
            }
            // Stretched: the pixels whose centres are in dst, with the old pixels from the one
            // under the first one's centre to the one under the last one's, so parts that meet
            // cover pixels that meet, and a part narrower than a pixel draws too.
            const double to0 = pixel_edge(n.at(d));
            const double to1 = pixel_edge(n.at(d + dst_length));
            if (!(to1 > to0)) {
                return {0.0, 0.0, 0.0, 0.0};
            }
            const double from = n.at(d);
            const double span = n.length(dst_length);
            const auto under = [&](double centre) {
                const double old = std::floor(t.at(p + (centre - from) / span * length)) - origin;
                return std::clamp(old, 0.0, size - 1.0);
            };
            // The first of the target's pixels whose old pixel is @p v or past it; to1 if none.
            // under() never falls as the centre moves on, so the pixels whose old pixel the
            // window showed are one run, found by halving; a range of any double's size
            // takes fewer than 1100 halvings.
            const auto first_from = [&](double v) {
                double lo = to0;
                double hi = to1;
                for (int i = 0; i < 1100 && lo < hi; ++i) {
                    const double mid = std::min(std::floor(lo + (hi - lo) / 2.0), hi - 1.0);
                    if (under(mid + 0.5) >= v) {
                        hi = mid;
                    } else {
                        lo = mid + 1.0;
                    }
                }
                return lo;
            };
            const double q0 = first_from(shown0);
            const double q1 = first_from(shown1);
            if (!(q1 > q0)) {
                return {0.0, 0.0, 0.0, 0.0};
            }
            return {under(q0 + 0.5), under(q1 - 0.5) + 1.0, q0, q1};
        }
    }

    void fill_whole_pixels(const render_rect& r, const color& c) {
        if (!drawing::gpu_target_draws("a transition's fill")) {
            return;
        }
        const std::optional <rect> clip = drawing::painter().clip;
        const pixel_space px;
        const pixel_box box = pixels_in(r, px.mapping());
        if (box.empty()) {
            return;
        }
        auto& renderer = drawing::paint(c);
        if (!keep_to_area(renderer, clip, px.mapping())) {
            return;
        }
        const rect d = box.to_rect();
        DRAW_CHECK(renderer.fill_rect(sdlpp::rect <float>{ // sdlpp-ok: internal
            static_cast <float>(d.x), static_cast <float>(d.y), static_cast <float>(d.w), static_cast <float>(d.h)}));
    }

    old_picture picture_of(texture& shot, const pixel_mapping& window) {
        old_picture p;
        p.taken = window;
        const pixel_box area = pixels_in(render_rect{0.0f, 0.0f, static_cast <float>(window.units.width),
                                                     static_cast <float>(window.units.height)}, window);
        p.origin = point{saturated(area.x0), saturated(area.y0)};
        const dim size{saturated(area.x1 - area.x0), saturated(area.y1 - area.y0)};
        // The window's pixels in it: where the render area reaches past the window, the rest
        // is black, and never drawn.
        const auto shown_from = [](double origin) { return std::max(0.0, -origin); };
        const auto shown_to = [](double origin, int window, int length) {
            return std::min(static_cast <double>(length), static_cast <double>(window) - origin);
        };
        const double sx0 = shown_from(area.x0);
        const double sy0 = shown_from(area.y0);
        const double sx1 = std::max(sx0, shown_to(area.x0, window.target.size.width, size.width));
        const double sy1 = std::max(sy0, shown_to(area.y0, window.target.size.height, size.height));
        p.shown = pixel_box{sx0, sy0, sx1, sy1}.to_rect();
        auto into_picture = bind_pooled(p.texture, {size, colors::black}, true, target_geometry{size});
        if (!into_picture) {
            return p;                          // could not be made (logged)
        }
        // The window's pixels from the origin on, 1:1: the shot's premultiplied colour blended
        // over black. Where a scene left a pixel transparent the window shows black, so does
        // the picture.
        const sdlpp::rect <float> at{static_cast <float>(-area.x0), static_cast <float>(-area.y0), // sdlpp-ok: internal
                                     static_cast <float>(window.target.size.width),
                                     static_cast <float>(window.target.size.height)};
        if (!apply_style_modulation(shot, layer_style{.blend = blend_mode::blend})
            || !get_renderer().copy(shot.native(), std::nullopt, at).has_value()) {
            count_draw_failure();
        }
        // No modulation of its own: draw_old's tint is the only one.
        if (!apply_style_modulation(p.texture.get(), layer_style{})) {
            count_draw_failure();
        }
        p.texture.mark_drawn();                // a reset makes it need a redraw: lost
        return p;
    }

    running_transition::running_transition(transition t, old_picture picture, base_scene* scene) noexcept
        : m_transition(std::move(t)), m_picture(std::move(picture)), m_scene(scene) {
    }

    base_scene* running_transition::scene() const noexcept {
        return m_scene;
    }

    void running_transition::update(sim_duration dt) {
        m_transition.update(dt);
    }

    bool running_transition::finished() const {
        return m_transition.finished();
    }

    bool running_transition::lost() const {
        return !m_picture.texture || m_picture.texture.needs_redraw();
    }

    void running_transition::draw() const {
        ENFORCE(!lost(), "a transition whose old picture is lost is drawn");
        // The render area of the target the scene's picture is in, in render units: the old
        // picture covers it, stretched if the render size changed since the change.
        const dim units = pixel_mapping::of_bound_target().units;
        const transition_frame f(m_picture, render_rect{0.0f, 0.0f, static_cast <float>(units.width),
                                                        static_cast <float>(units.height)});
        m_transition.draw(f);
    }
}

namespace neutrino {
    transition_frame::transition_frame(const detail::old_picture& picture, render_rect area) noexcept
        : m_picture(&picture), m_area(area) {
    }

    const texture& transition_frame::old_picture() const noexcept {
        return m_picture->texture.get();
    }

    render_rect transition_frame::area() const noexcept {
        return m_area;
    }

    rect transition_frame::pixels(const render_rect& part) const {
        return detail::picture_pixels(*m_picture, m_area, part).to_rect();
    }

    void transition_frame::draw_old(const render_rect& part, const render_rect& dst, const color& tint) const {
        ENFORCE(detail::finite(part), "draw_old: the part is not finite");
        if (!(part.w > 0.0f && part.h > 0.0f)) {
            return;                            // no area: nothing, as a wipe's at its end
        }
        // Judged in the old picture's pixels: an edge less than half a pixel outside area()
        // takes no pixel outside, so a part computed in floats is not refused for a rounding
        // error.
        const detail::pixel_box src = detail::picture_pixels(*m_picture, m_area, part);
        const texture& picture = m_picture->texture.get();
        const dim size = picture.size();
        ENFORCE(src.x0 >= 0.0 && src.y0 >= 0.0 && src.x1 <= size.width && src.y1 <= size.height,
                "draw_old: the part", part.x, part.y, part.w, part.h, "is not inside the area",
                m_area.w, "x", m_area.h);
        detail::drawing::require_not_target(picture, "draw_old");
        if (!detail::drawing::gpu_target_draws("draw_old")) {
            return;
        }
        // In whole pixels of the target, its presentation off: the picture lies on the
        // window's pixel grid, as the target does (a scene canvas mirrors the window).
        const detail::pixel_mapping& taken = m_picture->taken;
        const render_rect part_taken = detail::in_taken_units(part, m_area, taken);
        const std::optional <rect> clip = detail::drawing::painter().clip;
        const detail::pixel_space px;
        const detail::pixel_mapping& now = px.mapping();
        // Only the pixels the window showed: where the render area reached past it, the
        // picture holds nothing, and what is below shows.
        const rect& shown = m_picture->shown;
        const detail::drawn_axis x = detail::draw_axis(detail::x_of(taken), detail::x_of(now), m_picture->origin.x,
                                                       size.width, part_taken.x, part_taken.w, src.x0, src.x1,
                                                       dst.x, dst.w, shown.x, static_cast <double>(shown.x) + shown.w);
        const detail::drawn_axis y = detail::draw_axis(detail::y_of(taken), detail::y_of(now), m_picture->origin.y,
                                                       size.height, part_taken.y, part_taken.h, src.y0, src.y1,
                                                       dst.y, dst.h, shown.y, static_cast <double>(shown.y) + shown.h);
        const detail::pixel_box from{x.src0, y.src0, x.src1, y.src1};
        const detail::pixel_box to{x.to0, y.to0, x.to1, y.to1};
        if (from.empty() || to.empty()) {
            return;                            // no pixel of it there
        }
        auto& r = get_renderer();
        if (!detail::keep_to_area(r, clip, now)) {
            return;
        }
        detail::drawing::blend_source(picture);
        const detail::drawing::tint_scope tinted(picture, tint);
        const rect d = to.to_rect();
        DRAW_CHECK(r.copy(detail::drawing::drawable(picture), std::optional <rect>{from.to_rect()},
                          std::optional <sdlpp::rect <float>>{sdlpp::rect <float>{ // sdlpp-ok: internal
                              static_cast <float>(d.x), static_cast <float>(d.y),
                              static_cast <float>(d.w), static_cast <float>(d.h)}}));
    }
}
