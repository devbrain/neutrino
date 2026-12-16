//
// Created by igor on 16/12/2026.
//

#include "scene/running_transition.hh"

#include <cmath>
#include <utility>

#include <failsafe/enforce.hh>

#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/texture/texture.hh>

#include "video/painter/composite_draw.hh"

namespace neutrino {
    transition_frame::transition_frame(const texture& picture, render_rect area) noexcept
        : m_picture(&picture), m_area(area) {
    }

    const texture& transition_frame::old_picture() const noexcept {
        return *m_picture;
    }

    render_rect transition_frame::area() const noexcept {
        return m_area;
    }

    rect transition_frame::pixels(const render_rect& part) const {
        // The old picture covers the render area: its pixels per render unit, each way. Each
        // edge is rounded on its own, so parts that meet give pixel rectangles that meet.
        const dim size = m_picture->size();
        const double sx = m_area.w > 0.0f ? static_cast <double>(size.width) / static_cast <double>(m_area.w) : 0.0;
        const double sy = m_area.h > 0.0f ? static_cast <double>(size.height) / static_cast <double>(m_area.h) : 0.0;
        const auto edge = [](float at, double scale) {
            return static_cast <int>(std::lround(static_cast <double>(at) * scale));
        };
        const int x0 = edge(part.x, sx);
        const int y0 = edge(part.y, sy);
        return rect{x0, y0, edge(part.x + part.w, sx) - x0, edge(part.y + part.h, sy) - y0};
    }

    void transition_frame::draw_old(const render_rect& part, const render_rect& dst, const color& tint) const {
        ENFORCE(std::isfinite(part.x) && std::isfinite(part.y) && std::isfinite(part.w) && std::isfinite(part.h),
                "draw_old: the part is not finite");
        // Judged in the old picture's pixels: an edge less than half a pixel outside rounds onto
        // the picture's edge, so a part computed in floats is not refused for a rounding error.
        const rect src = pixels(part);
        if (src.w <= 0 || src.h <= 0) {
            return;                            // no area: nothing, as a wipe's at its end
        }
        const dim size = m_picture->size();
        ENFORCE(src.x >= 0 && src.y >= 0 && src.x + src.w <= size.width && src.y + src.h <= size.height,
                "draw_old: the part", part.x, part.y, part.w, part.h, "is not inside the area",
                m_area.w, "x", m_area.h);
        detail::draw_texture(*m_picture, dst, texture_draw_params{.src = src, .tint = tint});
    }
}

namespace neutrino::detail {
    running_transition::running_transition(transition t, texture_handle picture, base_scene* scene) noexcept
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

    void running_transition::draw() const {
        // The render area of the target the scene's picture is in, in render units: the old
        // picture covers it, stretched if the render size changed since the change.
        const dim units = pixel_mapping::of_bound_target().units;
        const transition_frame f(m_picture.get(), render_rect{0.0f, 0.0f, static_cast <float>(units.width),
                                                              static_cast <float>(units.height)});
        m_transition.draw(f);
    }
}
