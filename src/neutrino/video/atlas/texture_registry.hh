//
// Created by igor on 04/07/2026.
//

#pragma once

#include <cstdint>
#include <optional>
#include <source_location>
#include <string>
#include <vector>
#include <utility>
#include <unordered_map>

#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/texture/texture.hh>
#include <neutrino/video/atlas/atlas.hh>


namespace neutrino {
    /// @brief Where a picture of a registered atlas lies, and where it is held: what the queries
    ///        need. An empty picture has a place, but no page to lie on.
    struct picture_place {
        rect place;   ///< its rect on its page; {w, h} is its size
        anchor pivot; ///< where it is held when drawn

        /// @brief The pivot in the picture's own pixels.
        [[nodiscard]] fpoint pivot_point() const noexcept {
            if (pivot.units() == anchor::unit::fraction) {
                return {pivot.x() * static_cast <float>(place.w), pivot.y() * static_cast <float>(place.h)};
            }
            return {pivot.x(), pivot.y()};
        }
    };

    /// @brief A picture of a registered atlas as the draw calls need it: its page too.
    struct registered_picture {
        const texture* page; ///< the page texture it lies on; null for an empty picture, which draws nothing
        picture_place where; ///< its rect on @ref page, and its pivot
    };

    class gpu_texture_atlas {
        public:
            /// @param producer How to make the atlas again after a device reset; without one,
            ///        the CPU pages are kept under texture_loss_policy::cpu_images.
            /// @param where Where it was registered, for the message of a lost atlas.
            explicit gpu_texture_atlas(const sdlpp::renderer& renderer,
                                       image_atlas&& atlas,
                                       atlas_texture_format format,
                                       texture_filter filter,
                                       atlas_producer producer = {},
                                       std::source_location where = std::source_location::current());

            gpu_texture_atlas(const gpu_texture_atlas&) = delete;
            gpu_texture_atlas& operator =(const gpu_texture_atlas&) = delete;

            gpu_texture_atlas(gpu_texture_atlas&&) noexcept;
            gpu_texture_atlas& operator =(gpu_texture_atlas&&) noexcept;

            [[nodiscard]] std::size_t picture_count() const noexcept;
            /// @brief Where picture @p i lies and where it is held; no page needed.
            [[nodiscard]] picture_place place(std::size_t i) const;

            [[nodiscard]] std::pair<const texture&, rect> get(std::size_t i) const;
            [[nodiscard]] std::pair<texture&, rect> get(std::size_t i);

            [[nodiscard]] atlas_id id() const noexcept;

            /// How to make it again after a device reset; empty without one.
            [[nodiscard]] const atlas_producer& producer() const noexcept;

            /// Whether it has pages on the GPU: an atlas of empty pictures has none.
            [[nodiscard]] bool has_pages() const noexcept;

            /// After a render device reset: every page uploaded again, in place, from
            /// @p produced -- what producer() gave; the registry runs it, since it is game code
            /// that may unregister this very atlas -- or else from the kept CPU pages. Appends to
            /// @p lost why, if it could not be. ENFORCE: @p produced is given iff there is a
            /// producer.
            void restore(const sdlpp::renderer& renderer, std::optional <image_atlas> produced,
                         std::vector <std::string>& lost);

            /// "atlas N (k pages) registered at file:line": how a lost atlas is named.
            [[nodiscard]] std::string describe() const;
        private:
            atlas_id m_atlas;
            std::vector <texture> m_pages;
            std::vector <image_atlas::atlas_placement> m_rects;
            texture_filter m_filter;
            atlas_texture_format m_format;
            atlas_producer m_producer;
            /// The pages as registered, kept under texture_loss_policy::cpu_images when there is
            /// no producer.
            std::vector <image> m_cpu_pages;
            std::source_location m_made_at;
    };

    /**
     * @brief Owns uploaded texture atlases for the active renderer.
     *
     * The registry is an internal service used by the public texture-atlas upload API
     * and by renderers that need to resolve @ref atlas_id handles.
     */
    class texture_registry {
        public:
            /**
             * @brief Upload a CPU texture atlas and keep its picture placements and pivots.
             */
            atlas_id add(const sdlpp::renderer& renderer,
                     image_atlas&& atlas,
                     atlas_texture_format format = atlas_texture_format::automatic,
                     texture_filter filter = texture_filter::linear,
                     atlas_producer producer = {},
                     std::source_location where = std::source_location::current());

            [[nodiscard]] bool contains(atlas_id idx) const;
            [[nodiscard]] bool contains(atlas_id idx, std::size_t picture_idx) const;

            [[nodiscard]] std::size_t picture_count(atlas_id idx) const;

            /// @brief Picture @p picture_idx of atlas @p idx: its page, its rect there, its pivot.
            ///        An empty picture has no page: it draws nothing, and an atlas of only empty
            ///        pictures has no pages. ENFORCE: the atlas is registered and the index is
            ///        in range.
            [[nodiscard]] registered_picture picture(atlas_id idx, std::size_t picture_idx) const;
            /// @brief Where picture @p picture_idx of atlas @p idx lies, and its pivot; an empty
            ///        picture of an atlas with no pages has one too. ENFORCE: the atlas is
            ///        registered and the index is in range.
            [[nodiscard]] picture_place place(atlas_id idx, std::size_t picture_idx) const;
            std::pair<texture&, rect> get(atlas_id idx, std::size_t picture_idx);
            [[nodiscard]] std::pair<const texture&, rect> get(atlas_id idx, std::size_t picture_idx) const;

            void erase(atlas_id idx);

            /// After a render device reset: every atlas uploaded again (gpu_texture_atlas::restore).
            void restore(const sdlpp::renderer& renderer, std::vector <std::string>& lost);
        private:
            std::unordered_map<atlas_id, gpu_texture_atlas> m_atlas;
    };
}
