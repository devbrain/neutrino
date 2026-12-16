//
// Created by igor on 16/12/2026.
//

#include "scene/running_transition.hh"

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

        // @p part of @p area in the old picture's pixels: the window pixels it took in, from
        // the picture's origin.
        [[nodiscard]] pixel_box picture_pixels(const old_picture& p, const render_rect& area,
                                               const render_rect& part) noexcept {
            const pixel_box b = pixels_in(in_taken_units(part, area, p.taken), p.taken);
            return {b.x0 - p.origin.x, b.y0 - p.origin.y, b.x1 - p.origin.x, b.y1 - p.origin.y};
        }

        // The painter's clip @p clip, in render units, on the same pixels as a draw in
        // pixel space under @p now. Set while a pixel_space lives, which puts the target's
        // clip back.
        void clip_in_pixels(sdlpp::renderer& r, const std::optional <rect>& clip, // sdlpp-ok: internal
                            const pixel_mapping& now) {
            if (!clip) {
                return;
            }
            const pixel_box c = pixels_in(render_rect{static_cast <float>(clip->x), static_cast <float>(clip->y),
                                                      static_cast <float>(clip->w), static_cast <float>(clip->h)},
                                          now);
            if (!r.set_clip_rect(c.to_rect())) {
                count_draw_failure();
            }
        }
    }

    void fill_whole_pixels(const render_rect& r, const color& c) {
        if (!drawing::target_draws()) {
            return;
        }
        const std::optional <rect> clip = drawing::painter().clip;
        const pixel_space px;
        const pixel_box box = pixels_in(r, px.mapping());
        if (box.empty()) {
            return;
        }
        auto& renderer = drawing::paint(c);
        clip_in_pixels(renderer, clip, px.mapping());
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
        // Judged in the old picture's pixels: an edge less than half a pixel outside area()
        // takes no pixel outside, so a part computed in floats is not refused for a rounding
        // error.
        const detail::pixel_box src = detail::picture_pixels(*m_picture, m_area, part);
        if (src.empty()) {
            return;                            // no area: nothing, as a wipe's at its end
        }
        const texture& picture = m_picture->texture.get();
        const dim size = picture.size();
        ENFORCE(src.x0 >= 0.0 && src.y0 >= 0.0 && src.x1 <= size.width && src.y1 <= size.height,
                "draw_old: the part", part.x, part.y, part.w, part.h, "is not inside the area",
                m_area.w, "x", m_area.h);
        detail::drawing::require_not_target(picture, "draw_old");
        if (!detail::drawing::target_draws()) {
            return;
        }
        // In whole pixels of the target, its presentation off: the picture lies on the
        // window's pixel grid, as the target does (a canvas mirrors the window).
        const detail::pixel_mapping& taken = m_picture->taken;
        const render_rect part_taken = detail::in_taken_units(part, m_area, taken);
        const std::optional <rect> clip = detail::drawing::painter().clip;
        const detail::pixel_space px;
        const detail::pixel_mapping& now = px.mapping();
        const detail::axis tx = detail::x_of(taken);
        const detail::axis ty = detail::y_of(taken);
        const detail::axis nx = detail::x_of(now);
        const detail::axis ny = detail::y_of(now);
        detail::pixel_box to;
        // A part drawn at its own size moves by whole pixels and keeps them, so parts moved
        // together still meet; one drawn at another size takes the pixels whose centres are
        // in dst.
        if (nx.length(dst.w) == tx.length(part_taken.w)) {
            to.x0 = src.x0 + m_picture->origin.x + detail::pixel_edge(nx.at(dst.x) - tx.at(part_taken.x));
            to.x1 = to.x0 + (src.x1 - src.x0);
        } else {
            to.x0 = detail::pixel_edge(nx.at(dst.x));
            to.x1 = detail::pixel_edge(nx.at(static_cast <double>(dst.x) + dst.w));
        }
        if (ny.length(dst.h) == ty.length(part_taken.h)) {
            to.y0 = src.y0 + m_picture->origin.y + detail::pixel_edge(ny.at(dst.y) - ty.at(part_taken.y));
            to.y1 = to.y0 + (src.y1 - src.y0);
        } else {
            to.y0 = detail::pixel_edge(ny.at(dst.y));
            to.y1 = detail::pixel_edge(ny.at(static_cast <double>(dst.y) + dst.h));
        }
        if (to.empty()) {
            return;
        }
        auto& r = get_renderer();
        detail::clip_in_pixels(r, clip, now);
        detail::drawing::blend_source(picture);
        const detail::drawing::tint_scope tinted(picture, tint);
        const rect d = to.to_rect();
        DRAW_CHECK(r.copy(detail::drawing::drawable(picture), std::optional <rect>{src.to_rect()},
                          std::optional <sdlpp::rect <float>>{sdlpp::rect <float>{ // sdlpp-ok: internal
                              static_cast <float>(d.x), static_cast <float>(d.y),
                              static_cast <float>(d.w), static_cast <float>(d.h)}}));
    }
}
