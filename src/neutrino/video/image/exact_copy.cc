//
// Created by igor on 17/12/2026.
//

#include "video/image/exact_copy.hh"

#include <cstddef>
#include <cstring>
#include <utility>

#include <sdlpp/video/pixels.hh>

namespace neutrino::detail {
    sdlpp::expected <image, std::string> exact_copy(const image& img) {
        const auto width = static_cast <int>(img.width());
        const auto height = static_cast <int>(img.height());
        if (!img || width <= 0 || height <= 0) {
            return sdlpp::make_unexpectedf("Can not copy an empty image");
        }
        const int bits = sdlpp::bits_per_pixel(img.format());
        if (bits <= 0) {
            return sdlpp::make_unexpectedf("An image that is not rows of whole pixels (FourCC) cannot be copied exactly");
        }
        const auto from = img.pixels();
        if (from.empty()) {
            return sdlpp::make_unexpectedf("The pixels of the image cannot be read");
        }

        auto copy = image::create_rgb(width, height, img.format());
        if (!copy) {
            return sdlpp::make_unexpectedf("Can not create a copy:", copy.error());
        }
        if (const auto pal = img.get_palette()) {
            if (const auto set = copy->set_palette(pal); !set) {
                return sdlpp::make_unexpectedf("Can not set the palette of a copy:", set.error());
            }
        }
        const auto to = copy->pixels();
        if (to.empty()) {
            return sdlpp::make_unexpectedf("The pixels of a new copy cannot be written");
        }
        // A pixel's storage, which a padded format (XRGB8888: 24 bits in 4 bytes) has more of than
        // its bits; the formats under 8 bits per pixel take whole bytes, the last part padding.
        const auto pixels_wide = static_cast <std::size_t>(width);
        const int bytes = sdlpp::bytes_per_pixel(img.format());
        const std::size_t row = bytes >= 1 ? pixels_wide * static_cast <std::size_t>(bytes)
                                           : (pixels_wide * static_cast <std::size_t>(bits) + 7) / 8;
        for (std::size_t y = 0; y < static_cast <std::size_t>(height); ++y) {
            std::memcpy(to.data() + y * copy->pitch(), from.data() + y * img.pitch(), row);
        }
        if (const auto key = img.color_key()) {
            if (const auto set = copy->set_color_key(*key); !set) {
                return sdlpp::make_unexpectedf("Can not set the colour key of a copy:", set.error());
            }
        }
        if (const auto set = copy->set_blend_mode(sdlpp::blend_mode::none); !set) {
            return sdlpp::make_unexpectedf("Can not set the blend mode of a copy:", set.error());
        }
        return std::move(*copy);
    }
}
