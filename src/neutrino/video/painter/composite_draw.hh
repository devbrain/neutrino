//
// Created by igor on 22/11/2026.
//

#pragma once

#include <cstdint>
#include <optional>

#include <neutrino/video/blend_mode.hh>
#include <neutrino/video/flip_mode.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/painter/layer_style.hh>
#include <sdlpp/video/blend_mode.hh>
#include <sdlpp/utility/geometry.hh>

#include "video/texture/target_geometry.hh"

namespace neutrino {
    class texture;
}

// Drawing a finished layer with its style, or a scene canvas with its blend: the placement and the
// alpha rules the compositor and the copy of the scene canvases into the window share.

namespace neutrino::detail {
    /// The SDL blend a finished layer or scene canvas is drawn with: blended
    /// drawing into a transparent target leaves premultiplied colour in it, so @c blend and
    /// @c add become their premultiplied forms; the others are unchanged.
    [[nodiscard]] sdlpp::blend_mode premultiplied(blend_mode mode) noexcept; // sdlpp-ok: internal

    /// The SDL blend a layer of @p mode is drawn with at @p opacity: premultiplied(), except
    /// that a @c mod layer below full opacity is drawn with @c mul, which fades its tint
    /// (SDL's mod ignores alpha, so it cannot fade).
    [[nodiscard]] sdlpp::blend_mode composite_blend(blend_mode mode, float opacity) noexcept; // sdlpp-ok: internal

    /// Sets on @p t what @p s says about colour: composite_blend(), colour modulation
    /// @c tint × @c opacity and alpha modulation @c opacity (opacity clamped to 0..1; it scales
    /// colour too, because SDL's alpha modulation scales only alpha in the premultiplied
    /// modes). Set at every draw: a pooled texture keeps its last owner's. False if SDL refused
    /// one of them.
    [[nodiscard]] bool apply_style_modulation(texture& t, const layer_style& s);

    /**
     * @brief How render units land on the bound target's pixels: the target's geometry
     *        and where its logical presentation puts render space.
     *
     * A value, read once per target: the compositor keeps one for all the layers it draws
     * onto the same scene canvas.
     */
    struct pixel_mapping {
        /// The target, with the presentation pixel_space puts back.
        target_geometry target;
        /// The render area: where the logical presentation puts render space, in pixels; the
        /// whole target without a presentation.
        sdlpp::rect <float> area; // sdlpp-ok: internal
        /// Pixels per render unit.
        float scale_x{1.0f};
        float scale_y{1.0f};
        /// The render area's size in render units: the logical size under a presentation, the
        /// target's otherwise.
        dim units;

        /// @brief The mapping of the target bound now.
        [[nodiscard]] static pixel_mapping of_bound_target();
        /// @brief The pixel render space's (0, 0) lands on while the presentation is on: SDL
        ///        puts it on the whole pixel at or above-left of the render area's corner.
        [[nodiscard]] fpoint origin() const noexcept;
        /// @brief A rectangle in render units, in pixels.
        [[nodiscard]] sdlpp::rect <float> to_pixels(const rect& r) const noexcept; // sdlpp-ok: internal
        /// @copydoc to_pixels(const rect&) const
        [[nodiscard]] sdlpp::rect <float> to_pixels(const render_rect& r) const noexcept; // sdlpp-ok: internal
        /// @brief A displacement in render units, in pixels: scaled, not moved.
        [[nodiscard]] fpoint scaled(const render_delta& d) const noexcept;
    };

    /**
     * @brief Draws in the bound target's own pixels while it lives.
     *
     * Turns the target's logical presentation and clip off, so a texture that mirrors the
     * target lands 1:1 on its pixels; its mapping converts the settings given in render
     * units. Puts the presentation and the target's clip back as they were when it ends,
     * however the draws end. The target must stay bound meanwhile. Not copyable.
     */
    class pixel_space {
        public:
            /// @brief With the mapping of the target bound now.
            pixel_space();
            /// @brief With @p mapping, which must be the bound target's.
            explicit pixel_space(const pixel_mapping& mapping);
            /// @brief Puts back the presentation and the target's clip. Never throws: a failure
            ///        is counted in draw_failure_count().
            ~pixel_space();

            pixel_space(const pixel_space&) = delete;
            pixel_space& operator=(const pixel_space&) = delete;

            /// @brief How render units land on the target's pixels.
            [[nodiscard]] const pixel_mapping& mapping() const noexcept;
        private:
            pixel_mapping m_mapping;
            /// The target's clip before, put back as it was: the painter's, or one set
            /// straight on the renderer.
            std::optional <rect> m_clip;
    };

    /// True when drawing a texture with @p s, in place, onto a transparent target or onto the
    /// black window, gives the texture's pixels unchanged, alpha included: opacity 1, a white
    /// tint, no offset, scale, rotation, flip, source, destination or effects, and a blend of
    /// none or blend (add keeps the target's alpha). What lets a copy be skipped: the base
    /// layer's texture serving as the scene canvas, the bottom scene drawing straight into the
    /// window.
    [[nodiscard]] bool is_identity_style(const layer_style& s) noexcept;

    /// ENFORCE what draw_composited() needs of @p s: no diagonal flip; a finite rotation,
    /// opacity and offset, and pivot and destination if set; a finite scale that is not
    /// negative; a grid, if set, of 1 to 256 cells each way; no empty effect.
    void validate_style(const layer_style& s);

    /// Where draw_composited() puts a texture whose settings leave @c destination unset.
    enum class in_place : std::uint8_t {
        /// The texture mirrors the target: it lands on the same pixels.
        mirrored,
        /// The texture has a size of its own: it is stretched over the render area.
        render_area,
    };

    /**
     * @brief Where draw_composited() puts a texture: the part drawn, the rectangle it
     *        lands on, and its flip and turn about the pivot.
     */
    struct composite_placement {
        /// The part drawn, in the texture's pixels; unset: all of it.
        std::optional <sdlpp::rect <float>> source; // sdlpp-ok: internal
        /// The part drawn: @c source, or all of the texture.
        sdlpp::rect <float> part; // sdlpp-ok: internal
        /// The rectangle the part lands on, in the target's pixels, before the rotation.
        sdlpp::rect <float> destination; // sdlpp-ok: internal
        /// The centre of the rotation, from @c destination's top-left, in pixels.
        fpoint pivot;
        /// Clockwise, in degrees, about @c pivot.
        float rotation_degrees{0.0f};
        /// Applied to the part within @c destination, before the rotation.
        flip_mode flip{flip_mode::none};
    };

    /**
     * @brief Where draw_composited() puts a texture of @p size drawn with @p s through @p px;
     *        nothing for an empty texture or one that a scale of 0 makes vanish. The rules
     *        are draw_composited()'s. ENFORCE: validate_style(); a @c source with area,
     *        inside the texture: for a texture that mirrors the target, in render units,
     *        inside the render area and on the part of it the texture holds (all of it but
     *        what an overscan or an integer scale cuts off).
     */
    [[nodiscard]] std::optional <composite_placement> place_composited(dim size, const layer_style& s,
                                                                       in_place where,
                                                                       const pixel_mapping& px);

    /**
     * @brief The point of the texture, in its pixels, that lands on @p target_pixel when
     *        @p p draws it: the inverse of the placement's rotation, flip and stretch. A point
     *        outside the texture's drawn part maps outside @c part, on the same line.
     */
    [[nodiscard]] fpoint texture_point(const composite_placement& p, fpoint target_pixel) noexcept;

    /**
     * @brief The pixel of the target that the texture's point @p texel lands on when @p p
     *        draws it: the placement's stretch, flip and rotation. The inverse of
     *        texture_point().
     */
    [[nodiscard]] fpoint target_point(const composite_placement& p, fpoint texel) noexcept;

    /**
     * @brief Draws @p t into the bound target with @p s, inside @p space.
     *
     * @c source is in render units for a texture that mirrors the target, in its own pixels
     * otherwise; unset, all of it, or, stretched onto a @c destination, the render area of a
     * texture that mirrors the target, as far as the texture holds it. The rectangle it is drawn onto is @c destination, or,
     * unset, where @p where says: its @c source part, or all of it, in place. It is then flipped, scaled and rotated
     * about the pivot, measured from that rectangle — from the render area for a texture that
     * mirrors the target drawn whole — and moved by the offset, with
     * apply_style_modulation(). With effects, a grid is laid over that
     * part — over the render area for a texture that mirrors the target drawn whole, as far
     * as the texture holds it — where
     * those settings put its points, in render units, run through the effects and drawn as
     * draw_mesh() draws a texture: every corner tint × opacity, the blend composite_blend()'s,
     * the texture clamped. A scale of 0 draws nothing and runs no effect. A draw SDL refuses
     * is counted in draw_failure_count(). ENFORCE: place_composited()'s; a corner finite after
     * the effects.
     */
    void draw_composited(texture& t, const layer_style& s, in_place where,
                         const pixel_space& space);
}
