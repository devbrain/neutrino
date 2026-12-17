//
// Created by igor on 06/12/2026.
//
#pragma once

// Read access to an image_atlas's pages and placements (they are private: an atlas is
// addressed by picture, and pages are storage). font::create copies a font's pages for
// render_text and makes its atlas again from them after a device reset; tests inspect them.
// Header-only, so the library and the tests see the same definition.

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <failsafe/enforce.hh>

#include <neutrino/video/atlas/image_atlas.hh>

namespace neutrino::detail {
    struct image_atlas_access {
        /// @brief Where a picture landed: its page and its rect on that page.
        struct placement {
            unsigned page;
            rect dest;
        };

        static std::size_t page_count(const image_atlas& a) {
            return a.m_pages.size();
        }

        static const image& page(const image_atlas& a, std::size_t p) {
            ENFORCE(p < a.m_pages.size(), "Page", p, "is out of range");
            return a.m_pages[p];
        }

        static placement place(const image_atlas& a, std::size_t i) {
            ENFORCE(i < a.m_rects.size(), "Picture", i, "is out of range");
            return {a.m_rects[i].page, a.m_rects[i].picture};
        }

        /// @brief An atlas of @p pages with picture i at @p places[i]: one made again from what
        ///        its owner kept (a font's, after a device reset). Its pictures have no ids.
        static image_atlas make(atlas_id id, const std::vector <placement>& places, std::vector <image>&& pages) {
            std::vector <image_atlas::atlas_placement> rects;
            rects.reserve(places.size());
            for (const auto& p : places) {
                ENFORCE(p.page < pages.size(), "Page", p.page, "is out of range");
                rects.emplace_back(p.page, p.dest, anchor::top_left);
            }
            const std::vector <std::uint32_t> ids(rects.size(), 0);
            return {id, std::move(rects), std::move(pages), ids};
        }
    };
}
