//
// Created by igor on 19/12/2026.
//

#pragma once

/**
 * @file camera.hh
 * @brief The camera a scene draws its world through (painter.md §2.20).
 */

#include <neutrino/neutrino_export.h>
#include <neutrino/coordinates.hh>

namespace neutrino {
    /**
     * @brief What a draw at a @ref world_pos goes through: the world point shown at the centre
     *        of the layer drawn, and a zoom (painter.md §2.20).
     *
     * set_camera() makes it painter state: push_state() saves it, and each scene has its own.
     * The position's type decides what it applies to: a draw at a @ref world_pos goes through
     * it, one at a @c point or a @ref render_pos does not, so the world and a HUD can share a
     * layer. A world position @c p becomes the render position `(p - target) * zoom + size / 2`,
     * where @c size is the render size of the layer drawn, read at the draw; the draw's scale
     * is multiplied by the zoom, and the painter's snapping then applies as to any render
     * position.
     *
     * A parallax plane is another camera: with_parallax() moves the target toward
     * @ref parallax_rest, and the planes line up where the target is the rest.
     *
     * @code
     * set_camera(m_cam);
     * draw_sprite(world_pos{x, y}, hero);          // through the camera, scaled by its zoom
     * draw_sprite(point{8, 8}, icon);              // screen space
     * WITH_STATE() {
     *     set_camera(m_cam.with_parallax(0.25f, 0.05f));
     *     draw_mountains();                        // a plane a quarter as fast
     * }
     * @endcode
     */
    struct NEUTRINO_EXPORT camera {
        /// @brief The world point shown at the centre of the layer drawn.
        world_pos target{};
        /// @brief How many render pixels a world pixel takes: > 1 zooms in. Finite and
        ///        positive.
        float zoom{1.0f};
        /// @brief Where every parallax plane lines up: with_parallax() leaves the target here
        ///        when the target is here.
        world_pos parallax_rest{};

        /**
         * @brief The camera of a plane that moves @p x, @p y times as fast as this one, per axis:
         *        the target is moved toward @ref parallax_rest, to
         *        `parallax_rest + factor * (target - parallax_rest)`.
         *
         * At 1 the plane moves with the world, at 0 it stays where the rest shows it, and a
         * factor above 1 makes a foreground plane. The zoom and the rest are kept. The camera
         * knows no map types: a map layer's factors are passed in as numbers.
         *
         * @throws std::runtime_error when a factor is not finite.
         */
        [[nodiscard]] camera with_parallax(float x, float y) const;

        [[nodiscard]] friend bool operator==(const camera&, const camera&) = default;
    };

    /**
     * @brief The world area @p c shows on the bound target, the layer being drawn in a scene's
     *        render(): what a game culls with.
     *
     * The target's render size, read at the call, divided by the zoom and centred on the
     * target: the area within which a draw at a @ref world_pos lands on the layer.
     *
     * @throws std::runtime_error when @p c's zoom is not finite and positive, its target or rest
     *         is not finite, or the area it shows is too large to be finite (a zoom too close
     *         to 0, or a target too close to the limit of a float).
     */
    [[nodiscard]] NEUTRINO_EXPORT world_bounds visible_world_bounds(const camera& c);

    /**
     * @brief Where @p c shows the world point @p p: the render position a draw at @p p lands
     *        at, `(p - target) * zoom + size / 2`.
     *
     * The size is the bound target's, read at the call, as visible_world_bounds() reads it:
     * the layer being drawn in a scene's render(), the render size elsewhere. So a HUD label
     * can follow a world object, and a game can tell whether a point is on screen.
     *
     * @throws std::runtime_error when @p c's zoom is not finite and positive, its target or rest
     *         is not finite, or the result is not finite.
     */
    [[nodiscard]] NEUTRINO_EXPORT render_pos to_render_coords(world_pos p, const camera& c);

    /**
     * @brief The world point @p c shows at the render position @p p: the inverse of
     *        to_render_coords(world_pos, const camera&), `(p - size / 2) / zoom + target`.
     *
     * With the pointer's render position (to_render_coords() of an event's point), the world
     * point under the pointer: what a click picks. The size is read as for
     * to_render_coords(world_pos, const camera&). For a world drawn into a layer with a size of
     * its own, or placed by its style (a split-screen view on its destination), pick with
     * base_scene::world_under(), which undoes the layer's placement first.
     *
     * @throws std::runtime_error as to_render_coords(world_pos, const camera&) does.
     */
    [[nodiscard]] NEUTRINO_EXPORT world_pos to_world_coords(render_pos p, const camera& c);
}
