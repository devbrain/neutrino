//
// load_picture: one encoded image, from bytes or from a file, becomes picture 0 of a new atlas,
// held by its top-left, and draws as the image was; the filter defaults to linear like every
// atlas, and the requested one reaches the page; each call uploads a new atlas; what cannot be
// read or decoded throws.
//
#include <doctest/doctest.h>

#include <neutrino/video/atlas/picture_loader.hh>
#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"
#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"

#include <sdlpp/video/surface.hh>
#include <sdlpp/video/texture.hh>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    constexpr dim sample_size{3, 2};
    constexpr int target_size = 16;

    // Every pixel has a colour of its own, all opaque (BMP keeps them exactly).
    color pixel_of(int x, int y) {
        return color{static_cast <std::uint8_t>(40 + 60 * x), static_cast <std::uint8_t>(60 + 90 * y), 200, 255};
    }

    image sample() {
        auto b = rgba_image_builder(sample_size);
        for (int y = 0; y < sample_size.height; ++y) {
            for (int x = 0; x < sample_size.width; ++x) {
                b.set(x, y, pixel_of(x, y));
            }
        }
        return std::move(b).build();
    }

    std::vector <std::uint8_t> sample_bmp() {
        auto bytes = sdlpp::save_bmp(sample());
        REQUIRE(bytes.has_value());
        return std::move(*bytes);
    }

    // What @p draw leaves on a fresh target cleared to black.
    image drawn(const std::function <void()>& draw) {
        auto t = texture::create(dim{target_size, target_size}, texture_access::target);
        REQUIRE(t.has_value());
        const auto bound = t->bind(colors::black);
        draw();
        return get_renderer().read_pixels().value();
    }

    color at(const image& frame, int x, int y) {
        const auto px = frame.get_pixel(x, y);
        REQUIRE(px.has_value());
        return *px;
    }

    bool same_rgb(const color& a, const color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    }

    // @p picture drawn at (4, 4) shows the sample pixel for pixel, with black around it.
    void check_draws_sample(atlas_address picture) {
        const image frame = drawn([&] { draw_picture(point{4, 4}, picture); });
        for (int y = 0; y < sample_size.height; ++y) {
            for (int x = 0; x < sample_size.width; ++x) {
                CHECK(same_rgb(at(frame, 4 + x, 4 + y), pixel_of(x, y)));
            }
        }
        CHECK(same_rgb(at(frame, 3, 4), colors::black));
        CHECK(same_rgb(at(frame, 4 + sample_size.width, 4), colors::black));
        CHECK(same_rgb(at(frame, 4, 4 + sample_size.height), colors::black));
    }

    sdlpp::scale_mode page_scale_mode(atlas_address picture) {
        const auto& page = require_texture_registry().get(picture.atlas, picture.picture_idx).first;
        const auto mode = page.native().get_scale_mode();
        REQUIRE(mode.has_value());
        return *mode;
    }
}

TEST_SUITE("neutrino::video load_picture") {
    TEST_CASE("from bytes: picture 0 of a new atlas, drawn as the image was") {
        test::test_application app("load_picture bytes");
        const auto bytes = sample_bmp();
        const atlas loaded = load_picture(bytes, atlas_texture_format::automatic, texture_filter::nearest);
        const atlas_address picture = loaded.address(0);
        CHECK(picture.atlas.valid());
        CHECK(picture.atlas == atlas_id{loaded});
        CHECK(picture.picture_idx == 0);
        const picture_properties props = get_picture_properties(picture);
        CHECK(props.rect == rect{0, 0, sample_size.width, sample_size.height});
        CHECK(props.pivot == fpoint{0.0f, 0.0f});
        CHECK_THROWS(static_cast <void>(loaded.address(1)));
        check_draws_sample(picture);
    }

    TEST_CASE("from a file") {
        test::test_application app("load_picture file");
        const auto path = std::filesystem::temp_directory_path() / "neutrino_load_picture.bmp";
        save_bmp(sample(), path);
        const atlas loaded = load_picture(path, atlas_texture_format::automatic, texture_filter::nearest);
        std::filesystem::remove(path);
        const atlas_address picture = loaded.address(0);
        CHECK(get_picture_properties(picture).rect == rect{0, 0, sample_size.width, sample_size.height});
        check_draws_sample(picture);
    }

    TEST_CASE("linear by default, like every atlas; a requested filter reaches the page") {
        test::test_application app("load_picture filter");
        const auto bytes = sample_bmp();
        const atlas by_default = load_picture(bytes);
        CHECK(page_scale_mode(by_default.address(0)) == sdlpp::scale_mode::linear);
        const atlas nearest = load_picture(bytes, atlas_texture_format::automatic, texture_filter::nearest);
        CHECK(page_scale_mode(nearest.address(0)) == sdlpp::scale_mode::nearest);
    }

    TEST_CASE("each call uploads a new atlas; releasing one leaves the other") {
        test::test_application app("load_picture each call");
        const auto bytes = sample_bmp();
        std::optional <atlas> a = load_picture(bytes);
        const atlas b = load_picture(bytes);
        const atlas_address in_a = a->address(0);
        CHECK(in_a.atlas != b.address(0).atlas);
        a.reset();
        CHECK_THROWS(static_cast <void>(get_picture_properties(in_a)));
        CHECK(get_picture_properties(b.address(0)).rect == rect{0, 0, sample_size.width, sample_size.height});
    }

    TEST_CASE("what cannot be read or decoded throws") {
        test::test_application app("load_picture failures");
        const auto missing = std::filesystem::temp_directory_path() / "neutrino_load_picture_missing.bmp";
        std::filesystem::remove(missing);
        CHECK_THROWS_AS(static_cast <void>(load_picture(missing)), std::runtime_error);

        const std::vector <std::uint8_t> garbage{1, 2, 3, 4, 5, 6, 7, 8};
        CHECK_THROWS_AS(static_cast <void>(load_picture(garbage)), std::runtime_error);
    }
}
