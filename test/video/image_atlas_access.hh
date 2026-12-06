//
// Test helpers over the library's read access to an image_atlas's pages and placements
// (video/atlas/image_atlas_access.hh).
//
#pragma once

#include <cstddef>

#include "video/atlas/image_atlas_access.hh"

namespace atlas_test {
    inline std::size_t page_count(const neutrino::image_atlas& a) {
        return neutrino::detail::image_atlas_access::page_count(a);
    }

    inline const neutrino::image& page(const neutrino::image_atlas& a, std::size_t p) {
        return neutrino::detail::image_atlas_access::page(a, p);
    }

    inline neutrino::detail::image_atlas_access::placement place(const neutrino::image_atlas& a, std::size_t i) {
        return neutrino::detail::image_atlas_access::place(a, i);
    }
}
