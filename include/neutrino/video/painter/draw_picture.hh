//
// Created by igor on 03/07/2026.
//

#pragma once

/**
 * @file draw_picture.hh
 * @brief Drawing one picture of a registered atlas, at a point or fitted into a rectangle
 *        (render_model.md R50), placed and turned about its pivot (R51).
 *
 * The contract of primitives.hh applies: render-space coordinates, the pixel_snap policy,
 * draw-failure counting, and the current scene's painter state. A picture at a world_pos goes
 * through the scene's camera (camera.hh, painter.md §2.20).
 */

#include <neutrino/geometry_types.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/anchor.hh>
#include <neutrino/video/flip_mode.hh>
#include <neutrino/neutrino_export.h>

#include <concepts>
#include <cstdint>
#include <optional>

namespace neutrino {
    // A picture is one entry of a registered atlas, named by its atlas_address. draw_picture()
    // places it at a point or fits it into a rectangle. An invalid address (an atlas_id that was
    // never minted) is "no picture" and draws nothing, and so does an empty picture; an atlas
    // that is not registered, or a picture index out of range, fails ENFORCE.

    /// @brief How draw_picture() fits a picture into its destination rectangle.
    enum class fit_mode : std::uint8_t {
        stretch, ///< fill the rectangle; the picture's proportions follow it
        aspect,  ///< the largest size that fits inside, proportions kept, centred
        centre   ///< the picture's own size, centred; a picture larger than the rectangle overflows it
    };

    /**
     * @brief How draw_picture() places a picture.
     *
     * One rule for both forms: the picture is held by its @ref pivot. At a point, the pivot
     * lands on the point; in a rectangle, @ref fit_mode places the picture first and the pivot is
     * where that puts it. @ref scale grows or shrinks the picture about the pivot (in a
     * rectangle, on top of the fit); @ref rotation_degrees turns it clockwise about the pivot,
     * and 0 draws exactly as no rotation. @ref flip mirrors the picture and carries the pivot
     * with it, as a point of the picture: at a point the picture swings round the pivot (held
     * by its top-left, a horizontally flipped picture lies to the left of the point); in a
     * rectangle it stays in its box. A diagonal flip swaps the picture's axes (Tiled semantics:
     * diagonal first, then horizontal, then vertical). @ref tint multiplies colour and alpha
     * for this call only. @ref crop takes pixels off the picture's own edges (before the flip)
     * and leaves the rest where it would have been drawn.
     */
    struct quad_params {
        /// Unset: the picture's own pivot, given with it to image_bank_builder::add (top-left by default).
        std::optional <anchor> pivot{};
        float scale{1.0f};
        flip_mode flip{flip_mode::none};
        float rotation_degrees{0.0f};
        color tint{255, 255, 255, 255};
        insets crop{};
    };

    namespace detail {
        NEUTRINO_EXPORT void draw_picture(render_pos position, atlas_address picture, const quad_params& params);
        NEUTRINO_EXPORT void draw_picture(world_pos position, atlas_address picture, const quad_params& params);
        NEUTRINO_EXPORT void draw_picture(const render_rect& dst, atlas_address picture, fit_mode how,
                                          const quad_params& params);
    }

    /// @brief Draw @p picture with its pivot at @p position. @throws when @p params.scale is not
    ///        finite and positive, the rotation or the pivot is not finite or an inset is negative.
    NEUTRINO_EXPORT void draw_picture(const point& position, atlas_address picture,
                                      const quad_params& params = {});
    /// @brief Draw @p picture at render position @p position. @see draw_picture(const point&, atlas_address, const quad_params&)
    template<std::same_as <render_pos> P>
    void draw_picture(P position, atlas_address picture, const quad_params& params = {}) {
        detail::draw_picture(position, picture, params);
    }
    /// @brief Draw @p picture at world position @p position, through the current scene's
    ///        camera: at the render position the camera puts it, its scale multiplied by the
    ///        camera's zoom. @throws as draw_picture(const point&, atlas_address, const quad_params&),
    ///        when the scene has set no camera (set_camera()), and when the scale times the zoom
    ///        is not finite and greater than zero.
    template<std::same_as <world_pos> P>
    void draw_picture(P position, atlas_address picture, const quad_params& params = {}) {
        detail::draw_picture(position, picture, params);
    }

    /// @brief Draw @p picture fitted into @p dst as @p how says, then scaled and turned about its
    ///        pivot. A rectangle with no area draws nothing. @throws when @p params.scale is not
    ///        finite and positive, the rotation or the pivot is not finite, an inset is negative
    ///        or @p how is not a fit_mode.
    NEUTRINO_EXPORT void draw_picture(const rect& dst, atlas_address picture, fit_mode how = fit_mode::stretch,
                                      const quad_params& params = {});
    /// @brief Draw @p picture fitted into render rectangle @p dst. @see draw_picture(const rect&, atlas_address, fit_mode, const quad_params&)
    template<std::same_as <render_rect> R>
    void draw_picture(const R& dst, atlas_address picture, fit_mode how = fit_mode::stretch, const quad_params& params = {}) {
        detail::draw_picture(dst, picture, how, params);
    }
}
