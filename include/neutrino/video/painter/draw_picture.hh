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
 * draw-failure counting, and the current scene's painter state.
 */

#include <neutrino/geometry_types.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/flip_mode.hh>
#include <neutrino/neutrino_export.h>

#include <concepts>
#include <cstdint>
#include <optional>

namespace neutrino {
    // A picture is one entry of a registered atlas, named by its atlas_address. draw_picture()
    // places it at a point or fits it into a rectangle. An invalid address (an atlas_id that was
    // never minted) is "no picture" and draws nothing; an atlas that is not registered, or a
    // picture index out of range, fails ENFORCE.

    /// @brief How draw_picture() fits a picture into its destination rectangle.
    enum class fit_mode : std::uint8_t {
        stretch, ///< fill the rectangle; the picture's proportions follow it
        aspect,  ///< the largest size that fits inside, proportions kept, centred
        centre   ///< the picture's own size, centred; a picture larger than the rectangle overflows it
    };

    /**
     * @brief A point of a picture: where draw_picture() holds it, and what it turns about.
     *
     * Either a fraction of the picture's size -- the named anchors, or fraction() -- or a position
     * in the picture's own pixels, pixel(). Measured on the whole picture, before crop, flip,
     * scale and rotation. It may lie outside the picture: a picture held by a point beside it
     * orbits that point when it turns.
     */
    class anchor {
        public:
            /// @brief How an anchor's coordinates are measured.
            enum class unit : std::uint8_t {
                fraction, ///< of the picture's width and height: (0, 0) top-left, (1, 1) bottom-right
                pixel     ///< in the picture's own pixels, from its top-left
            };

            /// @brief The point @p x, @p y fractions of the picture's width and height in.
            [[nodiscard]] static constexpr anchor fraction(float x, float y) noexcept {
                return {x, y, unit::fraction};
            }

            /// @brief The point @p x, @p y pixels right of and below the picture's top-left.
            [[nodiscard]] static constexpr anchor pixel(float x, float y) noexcept {
                return {x, y, unit::pixel};
            }

            static const anchor top_left;      ///< fraction(0, 0)
            static const anchor top_centre;    ///< fraction(0.5, 0)
            static const anchor top_right;     ///< fraction(1, 0)
            static const anchor centre_left;   ///< fraction(0, 0.5)
            static const anchor centre;        ///< fraction(0.5, 0.5)
            static const anchor centre_right;  ///< fraction(1, 0.5)
            static const anchor bottom_left;   ///< fraction(0, 1)
            static const anchor bottom_centre; ///< fraction(0.5, 1)
            static const anchor bottom_right;  ///< fraction(1, 1)

            [[nodiscard]] constexpr float x() const noexcept { return m_x; }
            [[nodiscard]] constexpr float y() const noexcept { return m_y; }
            [[nodiscard]] constexpr unit units() const noexcept { return m_unit; }

            [[nodiscard]] friend constexpr bool operator==(const anchor&, const anchor&) noexcept = default;

        private:
            constexpr anchor(float x, float y, unit u) noexcept
                : m_x(x), m_y(y), m_unit(u) {
            }

            float m_x;
            float m_y;
            unit m_unit;
    };

    inline constexpr anchor anchor::top_left = anchor::fraction(0.0f, 0.0f);
    inline constexpr anchor anchor::top_centre = anchor::fraction(0.5f, 0.0f);
    inline constexpr anchor anchor::top_right = anchor::fraction(1.0f, 0.0f);
    inline constexpr anchor anchor::centre_left = anchor::fraction(0.0f, 0.5f);
    inline constexpr anchor anchor::centre = anchor::fraction(0.5f, 0.5f);
    inline constexpr anchor anchor::centre_right = anchor::fraction(1.0f, 0.5f);
    inline constexpr anchor anchor::bottom_left = anchor::fraction(0.0f, 1.0f);
    inline constexpr anchor anchor::bottom_centre = anchor::fraction(0.5f, 1.0f);
    inline constexpr anchor anchor::bottom_right = anchor::fraction(1.0f, 1.0f);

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
        /// Unset: the picture's own pivot -- its top-left until pictures carry one (sprite plan D9).
        std::optional <anchor> pivot{};
        float scale{1.0f};
        flip_mode flip{flip_mode::none};
        float rotation_degrees{0.0f};
        color tint{255, 255, 255, 255};
        insets crop{};
    };

    namespace detail {
        NEUTRINO_EXPORT void draw_picture(render_pos position, atlas_address picture, const quad_params& params);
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
