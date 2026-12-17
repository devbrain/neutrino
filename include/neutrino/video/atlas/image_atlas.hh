//
// Created by igor on 29/10/2026.
//

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include <neutrino/video/atlas/atlas_id.hh>
#include <neutrino/neutrino_export.h>
#include <neutrino/detail/id_strong_type.hh>
#include <neutrino/video/anchor.hh>
#include <neutrino/video/image/image_bank.hh>
#include <neutrino/geometry_types.hh>

namespace neutrino {


    /// @brief Which picture: picture @c picture_idx of atlas @c atlas. The handle a game keeps;
    ///        valid from build_atlas, drawable once the atlas is registered.
    struct NEUTRINO_EXPORT atlas_address {
        atlas_address(const atlas_id& atlas, std::size_t picture_idx);
        atlas_id atlas;
        std::size_t picture_idx;
    };

    class image_atlas;
    class gpu_texture_atlas;

    namespace detail {
        /// @brief Read access to an atlas's pages and placements, for the library and its tests
        ///        (defined in src/neutrino/video/atlas/image_atlas_access.hh).
        struct image_atlas_access;
    }
    /// @brief Pack @p bank's pictures onto pages (docs/images_atlases_sprites.md §3.3). The pages
    ///        hold each picture's own pixels: a colour or alpha modulation or a blend mode it
    ///        carries is how a draw would put it down, and is left out (a draw tints with
    ///        quad_params::tint and blends with the painter state).
    [[nodiscard]] NEUTRINO_EXPORT image_atlas build_atlas(const image_bank& bank,
                                                          std::optional <pixel_format> atlas_texture_format = {},
                                                          std::optional <dim> max_page = {});

    /// @brief @p img as an atlas of one picture on one page; its modulation and blend mode are
    ///        left out too.
    [[nodiscard]] NEUTRINO_EXPORT image_atlas build_atlas(const image& img,
                                                          std::optional <pixel_format> atlas_texture_format = {});

    class NEUTRINO_EXPORT image_atlas {
        friend image_atlas build_atlas(const image_bank&, std::optional <pixel_format>, std::optional <dim>);
        friend image_atlas build_atlas(const image& img, std::optional <pixel_format> atlas_texture_format);
        friend class gpu_texture_atlas;
        friend struct detail::image_atlas_access;
        public:
            image_atlas(const image_atlas&) = delete;
            image_atlas& operator =(const image_atlas&) = delete;

            image_atlas(image_atlas&&) noexcept;
            image_atlas& operator =(image_atlas&&) noexcept;



            /// @brief Number of pictures; equals the size of the bank the atlas was built from.
            [[nodiscard]] std::size_t picture_count() const noexcept;


            /// @brief Address of picture @p picture_idx, i.e. bank entry @p picture_idx. @throws std::runtime_error when out of range.
            [[nodiscard]] atlas_address address(size_t picture_idx) const;

            /// @brief Size of picture @p picture_idx. @throws std::runtime_error when out of range.
            [[nodiscard]] dim picture_size(size_t picture_idx) const;
            /// @brief The address of the picture whose bank entry had id @p id, or nullopt. Ids are
            /// the game's and need not be unique: when several pictures share @p id, the first
            /// one's address is returned.
            [[nodiscard]] std::optional <atlas_address> find_by_id(uint32_t id) const;

            /// @brief This atlas's id, assigned by build_atlas; every address's @c atlas equals it.
            [[nodiscard]] atlas_id id() const noexcept;

        private:

            struct atlas_placement {
                atlas_placement(unsigned page, const rect& picture, anchor pivot)
                    : page(page),
                      picture(picture),
                      pivot(pivot) {
                }
                unsigned page;
                rect picture;
                anchor pivot; // where the picture is held when drawn (image_bank::entry::pivot)
            };

            image_atlas(atlas_id self_id, std::vector<atlas_placement>&& rects, std::vector <image>&& pages, const std::vector <uint32_t>& ids);

        private:
            atlas_id m_atlas;
            std::vector <image> m_pages;
            std::vector <atlas_placement> m_rects; // m_rects[i] == where picture i (bank entry i) landed
            std::vector <std::pair <uint32_t, std::size_t>> m_by_id; // (id, position), sorted, for find_by_id
    };
}


