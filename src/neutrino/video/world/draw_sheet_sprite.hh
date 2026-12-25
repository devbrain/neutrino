//
// Created by igor on 03/07/2026.
//

#pragma once

/**
 * @file draw_sheet_sprite.hh
 * @brief The old sprite layer's draw calls: a registered sheet visual at a caller-supplied
 *        position, or stretched over a rectangle. Internal: only the world renderer draws with
 *        them, until it moves to the new sprite layer and the old one goes.
 *
 * The contract of painter/primitives.hh applies: render-space coordinates, the pixel_snap
 * policy, draw-failure counting, and the current scene's painter state.
 */

#include <neutrino/geometry_types.hh>
#include <neutrino/video/flip_mode.hh>
#include <neutrino/video/world/sprite_sheet.hh>

namespace neutrino {
    /**
     * @brief Draw-time render transform for a sheet visual drawn at a position.
     *
     * @ref scale is applied around the visual origin and must be finite and
     * greater than zero. Diagonal flips use Tiled-compatible semantics.
     * @ref rotation_degrees rotates the drawn sprite clockwise (screen space) about the
     * visual origin/anchor, applied on top of scale and flip; it must be finite. 0 means no
     * rotation and renders byte-identically to omitting it (e.g. a TMX hex-120 tile is
     * rotation_degrees = 120 composed with the cell flip). The params never mutate the
     * sprite sheet or its visuals.
     */
    struct sprite_draw_params {
        float scale{1.0f};
        flip_mode flip{flip_mode::none};
        float rotation_degrees{0.0f};
    };

    /**
     * @brief Draw a registered sprite visual with its origin/anchor at render position
     *        @p position.
     */
    void draw_sprite(
        const point& position,
        sprite_visual_ref visual,
        const sprite_draw_params& params = {});

    /**
     * @brief Draw a registered sprite visual stretched to fill an explicit
     *        destination rectangle, with optional H/V flip.
     *
     * Unlike the position+scale overload (which computes position and size
     * independently, and rounds each separately under pixel_snap::logical), the
     * caller supplies the exact integer destination. This lets
     * a tile renderer derive @p dst from two rounded world corners so adjacent tiles
     * share edges exactly under fractional zoom (no 1px seams). No rotation and no
     * diagonal flip on this path; use the position overload for those. An invalid
     * visual or a non-positive @p dst is a no-op.
     */
    void draw_sprite(
        const rect& dst,
        sprite_visual_ref visual,
        flip_mode flip = flip_mode::none);
}
