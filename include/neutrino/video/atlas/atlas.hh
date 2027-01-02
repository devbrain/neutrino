//
// Created by igor on 04/07/2026.
//

#pragma once

/**
 * @file atlas.hh
 * @brief @ref neutrino::atlas "atlas": a CPU atlas uploaded to the GPU, owned as a
 *        @ref neutrino::font "font" or a @ref neutrino::texture "texture" is, and the queries on
 *        its pictures.
 */

#include <cstddef>
#include <functional>
#include <source_location>

#include <neutrino/neutrino_export.h>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/texture/texture.hh>

namespace neutrino {
    /**
     * @brief Requested renderer texture format for an uploaded texture atlas.
     *
     * @ref automatic preserves the source surface format where the backend allows it.
     * Explicit formats express user intent for opaque RGB art, alpha textures, or
     * indexed/palette-driven rendering.
     */
    enum class atlas_texture_format {
        /**
         * @brief Let the upload path/backend choose from the source surface format.
         */
        automatic,
        /**
         * @brief Opaque RGB texture, useful for tiles, backgrounds, and backdrops.
         */
        rgb,
        /**
         * @brief RGBA texture, useful for sprites, glyphs, and alpha assets.
         */
        rgba,
        /**
         * @brief 8-bit indexed texture, useful for palette-based classic rendering.
         */
        indexed8
    };

    /**
     * @brief Makes an atlas again after a render device reset: the same pages, with every
     *        picture where it was. Its atlas id does not matter.
     *
     * Typically the code that built the atlas, run again: @c [] { return build_atlas(load_bank()); }.
     */
    using atlas_producer = std::function <image_atlas()>;

    /**
     * @brief An uploaded atlas: the pages of an @ref image_atlas as textures, and where each
     *        picture lies on them. Move-only, as a @ref font is: the atlas is released when it
     *        goes, and one that goes after the application is torn down has nothing left to
     *        release.
     *
     * @code{.cpp}
     * atlas sheet = atlas::create(build_atlas(bank));       // pivots come from the bank
     * atlas m_img = load_picture(assets::rotozoom_bmp);     // one picture: address(0)
     * draw_picture(point{10, 10}, sheet.address(3));
     * @endcode
     *
     * A picture is named by its @ref neutrino::atlas_address "atlas_address": address() gives one,
     * as @ref image_atlas::address did before the upload, and an address taken then is the same
     * one. It is good while the atlas is. Drawing or querying a picture of an atlas that went fails
     * ENFORCE, as a font_id of a font that went does; so does drawing from a sprite sheet made over
     * it, which must therefore go first.
     *
     * An atlas about to go gives neither its id nor an address:
     * `load_picture(file).address(0)` does not compile, as the atlas would be gone at the end
     * of the line.
     *
     * There is no empty atlas: one moved from holds none, and anything else is made by create()
     * or load_picture(). Code that has its atlas later holds a `std::optional <atlas>`.
     */
    class NEUTRINO_EXPORT atlas {
        public:
            /**
             * @brief Upload a CPU atlas.
             *
             * The upload consumes @p pictures: its pages become textures and its picture
             * placements and pivots are kept unchanged (nothing is repacked), so addresses
             * taken from it before the upload stay valid.
             *
             * After a render device reset the pages are uploaded again, in place, from what
             * @p producer returns; it must return as many pages, of the same sizes, with every
             * picture placed as before. Without a producer the atlas is lost then, which ends the
             * application, unless it runs with texture_loss_policy::cpu_images: then the CPU pages
             * are kept and uploaded again.
             *
             * @param pictures CPU atlas to upload; moved from.
             * @param format Requested upload format.
             * @param filter How every page is sampled when a picture is drawn at a different size.
             *        Defaults to linear, unlike standalone textures (nearest): atlas pages have
             *        always been linear-filtered. Pass texture_filter::nearest for pixel-exact art.
             * @param producer How to make the atlas again after a device reset; may be empty.
             * @param where Names the call in the message of a lost atlas.
             * @throws std::runtime_error when the application is not ready or a page cannot be
             *         uploaded.
             */
            [[nodiscard]] static atlas create(image_atlas&& pictures,
                                              atlas_texture_format format = atlas_texture_format::automatic,
                                              texture_filter filter = texture_filter::linear,
                                              atlas_producer producer = {},
                                              std::source_location where = std::source_location::current());

            atlas(atlas&& other) noexcept;
            atlas& operator=(atlas&& other) noexcept;
            atlas(const atlas&) = delete;
            atlas& operator=(const atlas&) = delete;
            ~atlas();

            /// @brief Picture @p picture_idx: entry @p picture_idx of the bank the atlas was built
            ///        from. @throws std::runtime_error when out of range, or on an atlas moved from.
            [[nodiscard]] atlas_address address(std::size_t picture_idx) const &;
            /// An atlas about to go names no picture: the address would outlive it.
            atlas_address address(std::size_t picture_idx) const && = delete;

            /// @brief The atlas's id, the same one @ref image_atlas::id returned; good while this
            ///        atlas is.
            operator atlas_id() const & noexcept;
            /// An atlas about to go gives no id: it would name an atlas already released.
            operator atlas_id() const && = delete;
        private:
            explicit atlas(atlas_id id) noexcept;

            atlas_id m_id;
    };

    // ------------------------------------------------------------------------------------
    // Queries
    // ------------------------------------------------------------------------------------

    /// @brief A picture of an uploaded atlas, as get_picture_properties() gives it.
    struct picture_properties {
        neutrino::rect rect; ///< the picture's own rectangle: {0, 0, width, height}
        fpoint pivot;        ///< where it is held when drawn, in its own pixels (a fraction can fall between them)
    };

    /// @brief The size and the pivot of @p picture.
    /// @throws std::runtime_error when its atlas went (or was never uploaded) or the index is out
    ///         of range.
    [[nodiscard]] NEUTRINO_EXPORT picture_properties get_picture_properties(const atlas_address& picture);
}
