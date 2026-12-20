//
// Created by igor on 19/12/2026.
//

#include <neutrino/video/painter/camera.hh>

#include <cmath>

#include <failsafe/enforce.hh>

#include "video/painter/camera_projection.hh"
#include "video/painter/draw_common.hh"
#include "video/texture/target_geometry.hh"

namespace neutrino {
    namespace {
        [[nodiscard]] bool finite(world_pos p) noexcept {
            return std::isfinite(p.x) && std::isfinite(p.y);
        }

        // Half of @p units, a render size, in world pixels at @p zoom.
        [[nodiscard]] world_delta half_of(dim units, float zoom) noexcept {
            return world_delta{static_cast <float>(units.width), static_cast <float>(units.height)} * (0.5f / zoom);
        }

        // Half the bound target's render size, in world pixels at @p zoom.
        [[nodiscard]] world_delta half_view(float zoom) {
            return half_of(detail::bound_target_geometry().units(), zoom);
        }
    }

    camera camera::with_parallax(float x, float y) const {
        ENFORCE(std::isfinite(x) && std::isfinite(y), "camera::with_parallax: the factors must be finite:", x, y);
        camera plane = *this;
        plane.target = world_pos{parallax_rest.x + x * (target.x - parallax_rest.x),
                                 parallax_rest.y + y * (target.y - parallax_rest.y)};
        return plane;
    }

    world_bounds visible_world_bounds(const camera& c) {
        detail::check_camera(c);
        const world_delta half = half_view(c.zoom);
        const world_bounds shown{c.target - half, c.target + half};
        ENFORCE(finite(shown.min) && finite(shown.max),
                "visible_world_bounds: the area the camera shows is too large to be finite; target, zoom:",
                c.target.x, c.target.y, c.zoom);
        return shown;
    }

    render_pos to_render_coords(world_pos p, const camera& c) {
        detail::check_camera(c);
        const world_delta at = (p - c.target) * c.zoom + half_view(1.0f);
        ENFORCE(std::isfinite(at.x) && std::isfinite(at.y),
                "to_render_coords: the render position is not finite; point, target, zoom:", p.x, p.y,
                c.target.x, c.target.y, c.zoom);
        return render_pos{at.x, at.y};
    }

    world_pos to_world_coords(render_pos p, const camera& c) {
        detail::check_camera(c);
        return detail::world_at(p, c, detail::bound_target_geometry().units(), "to_world_coords:");
    }

    namespace detail {
        void check_camera(const camera& c) {
            ENFORCE(std::isfinite(c.zoom) && c.zoom > 0.0f, "camera: the zoom must be finite and positive:", c.zoom);
            ENFORCE(finite(c.target), "camera: the target must be finite:", c.target.x, c.target.y);
            ENFORCE(finite(c.parallax_rest), "camera: the parallax rest must be finite:", c.parallax_rest.x,
                    c.parallax_rest.y);
        }

        world_pos world_at(render_pos p, const camera& c, dim units, const char* who) {
            check_camera(c);
            const world_delta from_centre = world_delta{p.x, p.y} - half_of(units, 1.0f);
            const world_pos at{c.target.x + from_centre.x / c.zoom, c.target.y + from_centre.y / c.zoom};
            ENFORCE(finite(at), who, "the world point is not finite; position, target, zoom:", p.x, p.y,
                    c.target.x, c.target.y, c.zoom);
            return at;
        }

        const camera& current_camera() {
            const painter_state& state = drawing::painter();
            ENFORCE(state.camera.has_value(), "a draw at a world_pos needs a camera: set_camera() first");
            return *state.camera;
        }

        render_pos projected(world_pos p) {
            const render_pos at = through_camera(p).position;
            ENFORCE(std::isfinite(at.x) && std::isfinite(at.y),
                    "a world position is not finite through the camera; position, render position:", p.x, p.y, at.x,
                    at.y);
            return at;
        }

        camera_projection through_camera(world_pos p) {
            const camera& c = current_camera();
            const world_delta half = half_view(1.0f);
            const world_delta at = (p - c.target) * c.zoom + half;
            return camera_projection{render_pos{at.x, at.y}, c.zoom};
        }
    }
}
