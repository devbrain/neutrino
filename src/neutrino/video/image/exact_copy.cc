//
// Created by igor on 17/12/2026.
//

#include "video/image/exact_copy.hh"

#include <cstddef>
#include <cstring>
#include <utility>

#include <failsafe/enforce.hh>
#include <sdlpp/video/palette.hh>
#include <sdlpp/video/pixels.hh>

namespace neutrino {
    namespace {
        // A new image of @p img's size and format holding its pixel rows; no palette, colour key
        // or modes yet.
        sdlpp::expected <image, std::string> copy_rows(const image& img) {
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
            const auto to = copy->pixels();
            if (to.empty()) {
                return sdlpp::make_unexpectedf("The pixels of a new copy cannot be written");
            }
            // A pixel's storage, which a padded format (XRGB8888: 24 bits in 4 bytes) has more of
            // than its bits; the formats under 8 bits per pixel take whole bytes, the last part
            // padding.
            const auto pixels_wide = static_cast <std::size_t>(width);
            const int bytes = sdlpp::bytes_per_pixel(img.format());
            const std::size_t row = bytes >= 1 ? pixels_wide * static_cast <std::size_t>(bytes)
                                               : (pixels_wide * static_cast <std::size_t>(bits) + 7) / 8;
            for (std::size_t y = 0; y < static_cast <std::size_t>(height); ++y) {
                std::memcpy(to.data() + y * copy->pitch(), from.data() + y * img.pitch(), row);
            }
            return std::move(*copy);
        }

        // Gives @p copy @p img's colour key, if it has one.
        sdlpp::expected <void, std::string> copy_key(const image& img, image& copy) {
            if (const auto key = img.color_key()) {
                if (const auto set = copy.set_color_key(*key); !set) {
                    return sdlpp::make_unexpectedf("Can not set the colour key of a copy:", set.error());
                }
            }
            return {};
        }

        // Gives @p copy a palette of its own with @p img's colours, if @p img has a palette.
        sdlpp::expected <void, std::string> copy_palette(const image& img, image& copy) {
            const auto pal = img.get_palette();
            if (!pal) {
                return {};
            }
            const auto colours = pal.colors();
            auto own = sdlpp::palette::create(static_cast <int>(colours.size()));
            if (!own) {
                return sdlpp::make_unexpectedf("Can not create the palette of a copy:", own.error());
            }
            for (std::size_t i = 0; i < colours.size(); ++i) {
                const auto& c = colours[i];
                if (const auto set = own->set_color(i, sdlpp::color{c.r, c.g, c.b, c.a}); !set) {
                    return sdlpp::make_unexpectedf("Can not set a colour of a copy's palette:", set.error());
                }
            }
            if (const auto set = copy.set_palette(*own); !set) {
                return sdlpp::make_unexpectedf("Can not set the palette of a copy:", set.error());
            }
            return {};
        }
    }

    namespace detail {
        sdlpp::expected <image, std::string> exact_copy(const image& img) {
            auto copy = copy_rows(img);
            if (!copy) {
                return copy;
            }
            if (const auto pal = img.get_palette()) {
                if (const auto set = copy->set_palette(pal); !set) {
                    return sdlpp::make_unexpectedf("Can not set the palette of a copy:", set.error());
                }
            }
            if (const auto set = copy_key(img, *copy); !set) {
                return sdlpp::make_unexpected(set.error());
            }
            if (const auto set = copy->set_blend_mode(sdlpp::blend_mode::none); !set) {
                return sdlpp::make_unexpectedf("Can not set the blend mode of a copy:", set.error());
            }
            return copy;
        }
    }

    image copy_image(const image& img) {
        auto copy = copy_rows(img);
        if (!copy) {
            THROW_RUNTIME("copy_image:", copy.error());
        }
        if (const auto set = copy_palette(img, *copy); !set) {
            THROW_RUNTIME("copy_image:", set.error());
        }
        if (const auto set = copy_key(img, *copy); !set) {
            THROW_RUNTIME("copy_image:", set.error());
        }
        const auto blend = img.get_blend_mode();
        const auto colour = img.get_color_mod();
        const auto alpha = img.get_alpha_mod();
        if (!blend || !colour || !alpha) {
            THROW_RUNTIME("copy_image: the modes of the image cannot be read");
        }
        if (!copy->set_blend_mode(*blend) || !copy->set_color_mod(*colour) || !copy->set_alpha_mod(*alpha)) {
            THROW_RUNTIME("copy_image: the modes of a copy cannot be set");
        }
        return std::move(*copy);
    }
}
