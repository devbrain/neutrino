//
// Created by igor on 04/07/2026.
//

#pragma once

#include <vector>
#include <cstdint>
#include <span>
#include <neutrino/neutrino_export.h>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/image/image.hh>

namespace neutrino {
    /**
     * @brief A CPU-resident bitmask representing solid vs transparent pixels of a sprite frame.
     *
     * Used for per-pixel collision detection.
     */
    class NEUTRINO_EXPORT bitmask {
        public:
            bitmask() = default;

            /**
             * @brief Construct an empty bitmask with specified dimensions.
             */
            bitmask(int width, int height);

            /// @brief Width of the mask in pixels.
            [[nodiscard]] int width() const noexcept { return m_width; }
            /// @brief Height of the mask in pixels.
            [[nodiscard]] int height() const noexcept { return m_height; }

            /**
             * @brief Set the collision bit at coordinates (x, y).
             * @param x Column of the bit to set.
             * @param y Row of the bit to set.
             * @param val true marks the pixel solid, false transparent.
             */
            void set(int x, int y, bool val);

            /**
             * @brief Get the collision bit at coordinates (x, y).
             */
            [[nodiscard]] bool get(int x, int y) const noexcept;

            /**
             * @brief The bits of row @p y, one byte per pixel (non-zero = solid).
             * @throws std::runtime_error when @p y is outside the mask.
             */
            [[nodiscard]] std::span <const std::uint8_t> row(int y) const;

            /**
             * @brief Checks if this bitmask overlaps/collides with another bitmask.
             * @param other The other bitmask to test against.
             * @param dx Relative X offset of the other bitmask.
             * @param dy Relative Y offset of the other bitmask.
             * @return true if solid pixels overlap, false otherwise.
             */
            [[nodiscard]] bool overlaps(const bitmask& other, int dx, int dy) const noexcept;

        private:
            int m_width{0};
            int m_height{0};
            std::vector<uint8_t> m_bits;
    };

    /**
     * @brief The collision mask of @p area of @p img: a pixel is solid unless its alpha is 0
     *        or it is the image's colour key.
     *
     * Masks are made on demand; the engine keeps none (`images_atlases_sprites.md` §6). The
     * mask is @p area's size, its (0, 0) the area's top-left pixel.
     *
     * An indexed image (INDEX1, INDEX4, INDEX8) is read by index: the colour key's index alone
     * is transparent, also when another entry has its colour, and the palette is not read, so
     * the mask holds after a palette swap. On any other image the key is a colour, matched at
     * any alpha, as a draw leaves it out. Such an image is converted to RGBA once per call; a
     * game masking many pictures of one sheet slices it first (slice_image) and masks each
     * picture.
     *
     * @throws std::runtime_error when @p area is empty or not inside @p img, or its pixels
     *         cannot be read, as those of an indexed format other than INDEX1, INDEX4 and
     *         INDEX8 cannot.
     */
    [[nodiscard]] NEUTRINO_EXPORT bitmask make_bitmask(const image& img, rect area);
}