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

        // Half the bound target's render size, in world pixels at @p zoom.
        [[nodiscard]] world_delta half_view(float zoom) {
            const dim units = detail::bound_target_geometry().units();
            return world_delta{static_cast <float>(units.width), static_cast <float>(units.height)} * (0.5f / zoom);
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

    namespace detail {
        void check_camera(const camera& c) {
            ENFORCE(std::isfinite(c.zoom) && c.zoom > 0.0f, "camera: the zoom must be finite and positive:", c.zoom);
            ENFORCE(finite(c.target), "camera: the target must be finite:", c.target.x, c.target.y);
            ENFORCE(finite(c.parallax_rest), "camera: the parallax rest must be finite:", c.parallax_rest.x,
                    c.parallax_rest.y);
        }

        camera_projection through_camera(world_pos p) {
            const painter_state& state = drawing::painter();
            ENFORCE(state.camera.has_value(), "a draw at a world_pos needs a camera: set_camera() first");
            const camera& c = *state.camera;
            const world_delta half = half_view(1.0f);
            const world_delta at = (p - c.target) * c.zoom + half;
            return camera_projection{render_pos{at.x, at.y}, c.zoom};
        }
    }
}
