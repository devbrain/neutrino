//
// Created by igor on 26/12/2026.
//

#include <neutrino/video/canvas/pixel_color.hh>

#include <stdexcept>
#include <string>

namespace neutrino {
    pixel_color::pixel_color(const color& c) noexcept
        : m_color(c) {
    }

    void pixel_color::refuse(const std::string& index) {
        throw std::invalid_argument("a palette entry is 0-255, not " + index);
    }
}
