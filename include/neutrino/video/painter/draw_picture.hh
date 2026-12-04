//
// Created by igor on 03/07/2026.
//

#pragma once

/**
 * @file draw_picture.hh
 * @brief Drawing one picture of a registered atlas, at a point or fitted into a rectangle
 *        (render_model.md R50).
 *
 * The contract of primitives.hh applies: render-space coordinates, the pixel_snap policy,
 * draw-failure counting, and the current scene's painter state.
 */

#include <neutrino/geometry_types.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/flip_mode.hh>
#include <neutrino/neutrino_export.h>

#include <concepts>
#include <cstdint>

namespace neutrino {
    // A picture is one entry of a registered atlas, named by its atlas_address. draw_picture()
    // places it at a point or fits it into a rectangle. An invalid address (an atlas_id that was
    // never minted) is "no picture" and draws nothing; an atlas that is not registered, or a
    // picture index out of range, fails ENFORCE.

    /// @brief How draw_picture() fits a picture into its destination rectangle.
    enum class fit : std::uint8_t {
        stretch, ///< fill the rectangle; the picture's proportions follow it
        aspect,  ///< the largest size that fits inside, proportions kept, centred
        centre   ///< the picture's own size, centred; a picture larger than the rectangle overflows it
    };

    /**
     * @brief How draw_picture() places a picture.
     *
     * @ref scale and @ref rotation_degrees work about the picture's top-left, which is the point
     * given to draw_picture(); the rectangle form takes no scale (its @ref fit sets the size) and
     * rotates about the rectangle's centre. @ref flip mirrors the picture; at a point it mirrors
     * the top-left with it, so a horizontally flipped picture lies to the left of the point. A
     * diagonal flip swaps the picture's axes (Tiled semantics: diagonal first, then horizontal,
     * then vertical). @ref rotation_degrees turns clockwise; 0 draws exactly as no rotation.
     * @ref tint multiplies colour and alpha for this call only. @ref crop takes pixels off the
     * picture's own edges (before the flip) and leaves the rest where it would have been drawn.
     */
    struct quad_params {
        float scale{1.0f};
        flip_mode flip{flip_mode::none};
        float rotation_degrees{0.0f};
        color tint{255, 255, 255, 255};
        insets crop{};
    };

    namespace detail {
        NEUTRINO_EXPORT void draw_picture(render_pos position, atlas_address picture, const quad_params& params);
        NEUTRINO_EXPORT void draw_picture(const render_rect& dst, atlas_address picture, fit how,
                                          const quad_params& params);
    }

    /// @brief Draw @p picture with its top-left at @p position. @throws when @p params.scale is
    ///        not finite and positive, the rotation is not finite or an inset is negative.
    NEUTRINO_EXPORT void draw_picture(const point& position, atlas_address picture,
                                      const quad_params& params = {});
    /// @brief Draw @p picture at render position @p position. @see draw_picture(const point&, atlas_address, const quad_params&)
    template<std::same_as <render_pos> P>
    void draw_picture(P position, atlas_address picture, const quad_params& params = {}) {
        detail::draw_picture(position, picture, params);
    }

    /// @brief Draw @p picture fitted into @p dst as @p how says. A rectangle with no area draws
    ///        nothing. @throws when @p params.scale is not 1, the rotation is not finite, an
    ///        inset is negative or @p how is not a fit.
    NEUTRINO_EXPORT void draw_picture(const rect& dst, atlas_address picture, fit how = fit::stretch,
                                      const quad_params& params = {});
    /// @brief Draw @p picture fitted into render rectangle @p dst. @see draw_picture(const rect&, atlas_address, fit, const quad_params&)
    template<std::same_as <render_rect> R>
    void draw_picture(const R& dst, atlas_address picture, fit how = fit::stretch, const quad_params& params = {}) {
        detail::draw_picture(dst, picture, how, params);
    }
}
