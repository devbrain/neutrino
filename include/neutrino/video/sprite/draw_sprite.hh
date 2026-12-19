//
// Created by igor on 03/07/2026.
//

#pragma once

/**
 * @file draw_sprite.hh
 * @brief Drawing a frame of a @ref sprite (sprite.hh), an instance's current frame
 *        (sprite_instance.hh), and the old layer's sprite visual, appearance or runtime state,
 *        at a caller-supplied position.
 *
 * The contract of painter/primitives.hh applies: render-space coordinates, the pixel_snap
 * policy, draw-failure counting, and the current scene's painter state.
 */

#include <neutrino/geometry_types.hh>
#include <neutrino/video/flip_mode.hh>
#include <neutrino/video/sprite/sprite_state.hh>
#include <neutrino/video/sprite/sprite.hh>
#include <neutrino/video/sprite/sprite_instance.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/neutrino_export.h>

#include <concepts>
#include <cstddef>

namespace neutrino {
    /**
     * @brief Draw-time render transform shared by every draw_sprite overload.
     *
     * @ref scale is applied around the visual origin and must be finite and
     * greater than zero. @ref flip composes with a drawn appearance's intrinsic
     * flip by toggling flags (each flip is an involution), so drawing a
     * left-authored frame with a horizontal draw flip renders it facing right.
     * Diagonal flips use Tiled-compatible semantics. @ref rotation_degrees rotates
     * the drawn sprite clockwise (screen space) about the visual origin/anchor,
     * applied on top of scale and flip; it must be finite. 0 means no rotation and
     * renders byte-identically to omitting it (e.g. a TMX hex-120 tile is
     * rotation_degrees = 120 composed with the cell flip). The params never mutate
     * the sprite sheet, visual, appearance, or runtime sprite state.
     */
    struct sprite_draw_params {
        float scale{1.0f};
        flip_mode flip{flip_mode::none};
        float rotation_degrees{0.0f};
    };

    /**
     * @brief Draw a sheet visual at a caller-supplied position.
     *
     * @p position is the visual origin/anchor in render coordinates. The sprite
     * system does not store world position; callers provide it from their own
     * transform/scene/physics layer.
     */
    NEUTRINO_EXPORT void draw_sprite(
        const point& position,
        const sprite_sheet& sheet,
        sprite_visual_id visual,
        const sprite_draw_params& params = {});

    /**
     * @brief Draw a registered sprite visual at a caller-supplied position.
     */
    NEUTRINO_EXPORT void draw_sprite(
        const point& position,
        sprite_visual_ref visual,
        const sprite_draw_params& params = {});

    /**
     * @brief Draw a registered sprite visual stretched to fill an explicit
     *        destination rectangle, with optional H/V flip.
     *
     * Unlike the position+scale overloads (which compute position and size
     * independently, and round each separately under pixel_snap::logical), the
     * caller supplies the exact integer destination. This lets
     * a tile renderer derive @p dst from two rounded world corners so adjacent tiles
     * share edges exactly under fractional zoom (no 1px seams). No rotation and no
     * diagonal flip on this path; use the position overload for those. An invalid
     * visual or a non-positive @p dst is a no-op.
     */
    NEUTRINO_EXPORT void draw_sprite(
        const rect& dst,
        sprite_visual_ref visual,
        flip_mode flip = flip_mode::none);

    /**
     * @brief Draw a sprite appearance at a caller-supplied position.
     *
     * Invisible appearances and appearances without a valid visual are skipped.
     * @p params.flip composes with the appearance's own flip.
     */
    NEUTRINO_EXPORT void draw_sprite(
        const point& position,
        const sprite_appearance& appearance,
        const sprite_draw_params& params = {});

    /**
     * @brief Draw a runtime sprite state at a caller-supplied position.
     *
     * The current appearance is resolved from the internal sprite manager, so
     * animated states advance automatically with the application update loop.
     * @p params.flip composes with the resolved appearance's own flip.
     */
    NEUTRINO_EXPORT void draw_sprite(
        const point& position,
        sprite_state_id state,
        const sprite_draw_params& params = {});

    // ---- float render-space overloads (see painter/primitives.hh) ---------------------------------

    namespace detail {
        NEUTRINO_EXPORT void draw_sprite(render_pos position, const sprite_sheet& sheet,
                                         sprite_visual_id visual, const sprite_draw_params& params);
        NEUTRINO_EXPORT void draw_sprite(render_pos position, sprite_visual_ref visual,
                                         const sprite_draw_params& params);
        NEUTRINO_EXPORT void draw_sprite(render_pos position, const sprite_appearance& appearance,
                                         const sprite_draw_params& params);
        NEUTRINO_EXPORT void draw_sprite(render_pos position, sprite_state_id state,
                                         const sprite_draw_params& params);
    }

    /// @brief Draw a sheet visual with its origin/anchor at render position @p position.
    ///        Under pixel_snap::off the origin and size are not rounded, so a fractional
    ///        @c params.scale yields fractional extents.
    template<std::same_as <render_pos> P>
    void draw_sprite(P position, const sprite_sheet& sheet, sprite_visual_id visual,
                     const sprite_draw_params& params = {}) {
        detail::draw_sprite(position, sheet, visual, params);
    }
    /// @brief Draw a registered sprite visual at render position @p position.
    template<std::same_as <render_pos> P>
    void draw_sprite(P position, sprite_visual_ref visual, const sprite_draw_params& params = {}) {
        detail::draw_sprite(position, visual, params);
    }
    /// @brief Draw a sprite appearance at render position @p position (skipped if invisible).
    template<std::same_as <render_pos> P>
    void draw_sprite(P position, const sprite_appearance& appearance, const sprite_draw_params& params = {}) {
        detail::draw_sprite(position, appearance, params);
    }
    /// @brief Draw a runtime sprite state at render position @p position.
    template<std::same_as <render_pos> P>
    void draw_sprite(P position, sprite_state_id state, const sprite_draw_params& params = {}) {
        detail::draw_sprite(position, state, params);
    }

    // ---- sprites (sprite.hh) ----------------------------------------------------------------------

    /**
     * @brief Draw frame @p frame of @p sprite: its image, as draw_picture() draws it at
     *        @p position, with the same @p params (pivot override, scale, flip, rotation, tint,
     *        crop). The image is held by its own pivot unless @c params.pivot is set.
     *
     * @throws std::runtime_error for an unknown sprite, a frame out of range, or an image whose
     *         atlas went.
     */
    NEUTRINO_EXPORT void draw_sprite(const point& position, sprite_id sprite, std::size_t frame,
                                     const quad_params& params = {});

    namespace detail {
        NEUTRINO_EXPORT void draw_sprite(render_pos position, sprite_id sprite, std::size_t frame,
                                         const quad_params& params);
        NEUTRINO_EXPORT void draw_sprite(world_pos position, sprite_id sprite, std::size_t frame,
                                         const quad_params& params);
    }

    /// @brief Draw frame @p frame of @p sprite at render position @p position, as
    ///        draw_picture() draws its image there.
    template<std::same_as <render_pos> P>
    void draw_sprite(P position, sprite_id sprite, std::size_t frame, const quad_params& params = {}) {
        detail::draw_sprite(position, sprite, frame, params);
    }

    /// @brief Draw frame @p frame of @p sprite at world position @p position, through the
    ///        current scene's camera, as draw_picture() draws its image there.
    template<std::same_as <world_pos> P>
    void draw_sprite(P position, sprite_id sprite, std::size_t frame, const quad_params& params = {}) {
        detail::draw_sprite(position, sprite, frame, params);
    }

    /**
     * @brief Draw @p instance's current frame at @p position: `draw_sprite(position,
     *        instance.sprite(), instance.frame(), params)`.
     *
     * @throws std::runtime_error when the instance's sprite went, or an image's atlas went.
     */
    NEUTRINO_EXPORT void draw_sprite(const point& position, const sprite_instance& instance,
                                     const quad_params& params = {});

    namespace detail {
        NEUTRINO_EXPORT void draw_sprite(render_pos position, const sprite_instance& instance,
                                         const quad_params& params);
        NEUTRINO_EXPORT void draw_sprite(world_pos position, const sprite_instance& instance,
                                         const quad_params& params);
    }

    /// @brief Draw @p instance's current frame at render position @p position.
    template<std::same_as <render_pos> P>
    void draw_sprite(P position, const sprite_instance& instance, const quad_params& params = {}) {
        detail::draw_sprite(position, instance, params);
    }

    /// @brief Draw @p instance's current frame at world position @p position, through the
    ///        current scene's camera.
    template<std::same_as <world_pos> P>
    void draw_sprite(P position, const sprite_instance& instance, const quad_params& params = {}) {
        detail::draw_sprite(position, instance, params);
    }
}
