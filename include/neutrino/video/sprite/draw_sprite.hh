//
// Created by igor on 03/07/2026.
//

#pragma once

/**
 * @file draw_sprite.hh
 * @brief Drawing a frame of a @ref neutrino::sprite "sprite" (sprite.hh), or an instance's current
 *        frame (sprite_instance.hh), at a caller-supplied position.
 *
 * The contract of painter/primitives.hh applies: render-space coordinates, the pixel_snap
 * policy, draw-failure counting, and the current scene's painter state.
 */

#include <neutrino/geometry_types.hh>
#include <neutrino/video/sprite/sprite.hh>
#include <neutrino/video/sprite/sprite_instance.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/neutrino_export.h>

#include <concepts>
#include <cstddef>

namespace neutrino {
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
