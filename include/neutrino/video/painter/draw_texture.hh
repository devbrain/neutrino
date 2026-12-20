//
// Created by igor on 03/07/2026.
//

#pragma once

/**
 * @file draw_texture.hh
 * @brief Drawing a texture: stretched over a rectangle, or mapped onto four corners.
 *
 * The contract of primitives.hh applies: render-space coordinates, the pixel_snap policy,
 * draw-failure counting, and the current scene's painter state, whose blend is used in the
 * form the texture's alpha mode needs (R49).
 *
 * Drawing the texture being drawn into -- a layer's or a canvas's own while it is bound --
 * fails ENFORCE (painter.md §2.15).
 */

#include <neutrino/geometry_types.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/flip_mode.hh>
#include <neutrino/video/texture/texture.hh>
#include <neutrino/neutrino_export.h>

#include <array>
#include <concepts>
#include <optional>

namespace neutrino {
    /**
     * @brief How draw_texture() maps a texture onto its destination.
     *
     * @ref src selects a sub-rectangle in texture pixels (unset: the whole texture). @ref flip
     * mirrors horizontally / vertically (a diagonal flip is not supported here -- use
     * draw_texture_quad()). @ref rotation_degrees rotates clockwise about @ref pivot, measured
     * in render units from the destination's top-left (unset: the destination's centre).
     * @ref tint multiplies the texture's colour and alpha for this draw only.
     */
    struct texture_draw_params {
        std::optional <rect> src{};
        flip_mode flip{flip_mode::none};
        float rotation_degrees{0.0f};
        std::optional <render_delta> pivot{};
        color tint{255, 255, 255, 255};
    };

    namespace detail {
        NEUTRINO_EXPORT void draw_texture(const texture& t, const render_rect& dst, const texture_draw_params& params);
    }

    /// @brief Draw @p t (or @c params.src of it) stretched over @p dst, in render space.
    template<std::same_as <render_rect> R>
    void draw_texture(const texture& t, const R& dst, const texture_draw_params& params = {}) {
        detail::draw_texture(t, dst, params);
    }
    /// @brief Draw @p t over the integer rectangle @p dst. @see draw_texture(const texture&, const R&, const texture_draw_params&)
    NEUTRINO_EXPORT void draw_texture(const texture& t, const rect& dst, const texture_draw_params& params = {});
    /// @brief Draw @p t 1:1 with its top-left at the origin of the current render target.
    NEUTRINO_EXPORT void draw_texture(const texture& t);

    /**
     * @brief Map @p t (or @p src of it) onto an arbitrary quadrilateral: @p corners are the
     *        destination of the source's top-left, top-right, bottom-right and bottom-left.
     *        Rotations, skews and perspective-like effects; @p tint as in texture_draw_params.
     */
    NEUTRINO_EXPORT void draw_texture_quad(const texture& t, const std::array <render_pos, 4>& corners,
                                           std::optional <rect> src = {},
                                           const color& tint = color{255, 255, 255, 255});
}
