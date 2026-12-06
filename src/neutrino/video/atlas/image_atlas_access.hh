//
// Created by igor on 06/12/2026.
//
#pragma once

// Read access to an image_atlas's pages and placements (they are private: an atlas is
// addressed by picture, and pages are storage). register_font copies a font's pages for
// render_text; tests inspect them. Header-only, so the library and the tests see the same
// definition.

#include <cstddef>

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
    };
}
