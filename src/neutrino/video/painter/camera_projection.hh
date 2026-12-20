//
// Created by igor on 19/12/2026.
//

#pragma once

#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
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

    /// @brief The current scene's camera. ENFORCE: a scene is current (R48), and it has set a
    ///        camera (O16).
    [[nodiscard]] const camera& current_camera();

    /// @brief @p p through the current scene's camera, onto the bound target's render space
    ///        (painter.md §2.20): `(p - target) * zoom + size / 2`. ENFORCE: a scene is
    ///        current (R48), and it has set a camera (O16).
    [[nodiscard]] camera_projection through_camera(world_pos p);

    /// @brief The render point @p p lands on through the current scene's camera, unsnapped:
    ///        where a shape or text at a world_pos goes. ENFORCE: as through_camera(), and a
    ///        finite point.
    [[nodiscard]] render_pos projected(world_pos p);

    /// @brief The world point @p c shows at @p p on a target @p units render units in size:
    ///        `(p - units / 2) / zoom + target`, to_world_coords() with the size given.
    ///        ENFORCE: check_camera(); a finite result (@p who names the call in the message).
    [[nodiscard]] world_pos world_at(render_pos p, const camera& c, dim units, const char* who);
}
