//
// copy_image: an independent copy -- the same size, format and pixels, a palette of its own with
// the same colours, the same colour key, blend mode and colour and alpha modulation; changing
// either image afterwards leaves the other; padded and sub-byte formats copied; an empty image
// refused.
//
#include <doctest/doctest.h>

#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/image/palette.hh>
#include <sdlpp/video/pixels.hh>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    color rgba_at(int x, int y) {
        return color{static_cast <std::uint8_t>(30 * x), static_cast <std::uint8_t>(40 * y), 77,
                     static_cast <std::uint8_t>(90 + x + y)};
    }

    image rgba_image(dim size) {
        auto b = rgba_image_builder(size);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, rgba_at(x, y));
            }
        }
        return std::move(b).build();
    }

    color pixel(const image& img, int x, int y) {
        const auto c = img.get_pixel(x, y);
        REQUIRE(c.has_value());
        return *c;
    }

    bool same(const color& a, const color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }

    palette ramp(int entries) {
        std::vector <std::uint8_t> bytes;
        for (int i = 0; i < entries; ++i) {
            bytes.push_back(static_cast <std::uint8_t>(8 * i));
            bytes.push_back(static_cast <std::uint8_t>(255 - 8 * i));
            bytes.push_back(static_cast <std::uint8_t>(3 * i));
        }
        return load_palette(bytes, palette_encoding::rgb8);
    }

    // Every pixel's index is (x + 2y) mod 16; index 15 is the colour key.
    image indexed_image(const palette& pal, dim size) {
        auto b = indexed_image_builder(size, pal, 15);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, static_cast <std::uint8_t>((x + 2 * y) % 16));
            }
        }
        return std::move(b).build();
    }

    std::vector <std::uint8_t> rows_of(const image& img) {
        const auto px = img.pixels();
        return {px.begin(), px.end()};
    }
}

TEST_SUITE("copy_image") {
    TEST_CASE("an RGBA image is copied pixel for pixel, and the copy is independent") {
        image original = rgba_image({5, 4});
        image copy = copy_image(original);
        REQUIRE(copy.width() == 5);
        REQUIRE(copy.height() == 4);
        CHECK(copy.format() == original.format());
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 5; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(same(pixel(copy, x, y), rgba_at(x, y)));
            }
        }
        REQUIRE(copy.put_pixel(2, 1, color{1, 2, 3, 4}).has_value());
        CHECK(same(pixel(original, 2, 1), rgba_at(2, 1)));
        REQUIRE(original.put_pixel(0, 0, color{9, 9, 9, 9}).has_value());
        CHECK(same(pixel(copy, 0, 0), rgba_at(0, 0)));
    }

    TEST_CASE("an indexed image keeps its indices, colours and colour key, with a palette of its own") {
        const palette pal = ramp(16);
        image original = indexed_image(pal, {7, 3});
        image copy = copy_image(original);
        CHECK(copy.format() == pixel_format::INDEX8);
        CHECK(rows_of(copy) == rows_of(original));
        REQUIRE(copy.get_palette());
        CHECK(copy.get_palette().to_vector() == original.get_palette().to_vector());
        REQUIRE(copy.color_key().has_value());
        CHECK(*copy.color_key() == 15u);

        const color before = original.get_palette().to_vector()[3];
        REQUIRE_FALSE(same(before, color{1, 1, 1, 255}));
        REQUIRE(copy.get_palette().set_color(3, color{1, 1, 1, 255}).has_value());
        CHECK(same(copy.get_palette().to_vector()[3], color{1, 1, 1, 255}));
        CHECK(same(original.get_palette().to_vector()[3], before));
    }

    TEST_CASE("the blend mode and the colour and alpha modulation are kept") {
        image original = rgba_image({2, 2});
        REQUIRE(original.set_blend_mode(sdlpp::blend_mode::add).has_value());
        REQUIRE(original.set_color_mod(color{10, 20, 30, 255}).has_value());
        REQUIRE(original.set_alpha_mod(99).has_value());
        const image copy = copy_image(original);
        CHECK(copy.get_blend_mode().value() == sdlpp::blend_mode::add);
        const color mod = copy.get_color_mod().value();
        CHECK(mod.r == 10);
        CHECK(mod.g == 20);
        CHECK(mod.b == 30);
        CHECK(copy.get_alpha_mod().value() == 99);
    }

    TEST_CASE("padded and sub-byte formats are copied row by row") {
        for (const pixel_format f : {pixel_format::RGB888, pixel_format::INDEX4MSB, pixel_format::INDEX1LSB}) {
            CAPTURE(static_cast <int>(f));
            auto made = image::create_rgb(9, 3, f);
            REQUIRE(made.has_value());
            image original = std::move(*made);
            auto px = original.pixels();
            for (std::size_t i = 0; i < px.size(); ++i) {
                px[i] = static_cast <std::uint8_t>(i * 37 + 11);
            }
            const image copy = copy_image(original);
            const auto a = original.pixels();
            const auto b = copy.pixels();
            const int bytes = sdlpp::bytes_per_pixel(f);
            const std::size_t row = bytes >= 1 ? 9 * static_cast <std::size_t>(bytes)
                                               : (9 * static_cast <std::size_t>(sdlpp::bits_per_pixel(f)) + 7) / 8;
            for (std::size_t y = 0; y < 3; ++y) {
                CAPTURE(y);
                for (std::size_t i = 0; i < row; ++i) {
                    CHECK(a[y * original.pitch() + i] == b[y * copy.pitch() + i]);
                }
            }
        }
    }

    TEST_CASE("an empty image is refused") {
        const image empty;
        CHECK_THROWS_AS((void) copy_image(empty), std::runtime_error);
    }
}
