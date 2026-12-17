//
// Created by igor on 17/12/2026.
//

#pragma once

/**
 * @file anchor.hh
 * @brief A point of a picture: where it is held when drawn, and what it turns about.
 *
 * A value type every video layer shares: an image in a bank carries one as its pivot
 * (sprite_layer_plan.md S3), the atlas keeps it, and draw_picture() and the mesh effects take
 * one.
 */

#include <cstdint>

namespace neutrino {
    /**
     * @brief A point of a picture: where it is held when drawn, and what it turns about.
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
}
