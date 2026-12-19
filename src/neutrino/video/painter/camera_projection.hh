//
// Created by igor on 19/12/2026.
//

#pragma once

#include <neutrino/coordinates.hh>
#include <neutrino/video/painter/camera.hh>

namespace neutrino::detail {
    /// @brief ENFORCE: @p c's zoom is finite and positive, and its target and rest are finite.
    ///        set_camera(), push_state() and visible_world_bounds() check with it.
    void check_camera(const camera& c);

    /// @brief A world position as a draw at a render position takes it: the position, and the
    ///        factor the draw's scale is multiplied by.
    struct camera_projection {
        render_pos position;
        float zoom;
    };

    /// @brief @p p through the current scene's camera, onto the bound target's render space
    ///        (painter.md §2.20): `(p - target) * zoom + size / 2`. ENFORCE: a scene is
    ///        current (R48), and it has set a camera (O16).
    [[nodiscard]] camera_projection through_camera(world_pos p);
}
