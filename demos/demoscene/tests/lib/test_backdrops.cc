//
// The pictures effects work on: water_reflection's skylines, pixelate's scenes and image_warp's
// pictures, each pinned by a hash of its entries and drawn whole, and a picture of the wrong size
// refused.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

#include <gallery/backdrops/mosaic_scenes.hh>
#include <gallery/backdrops/skylines.hh>
#include <gallery/backdrops/warp_pictures.hh>
#include <screen/display.hh>

#include "../harness.hh"

using demoscene::test::fnv1a;

namespace {
    using bytes = std::vector <std::uint8_t>;

    constexpr std::size_t skyline_entries =
        static_cast <std::size_t>(demoscene::screen_width) * static_cast <std::size_t>(demoscene::skyline_height);
    constexpr std::size_t screen_entries = static_cast <std::size_t>(demoscene::screen_pixel_count);
}

TEST_SUITE("demoscene::lib::backdrops") {
    TEST_CASE("draw_skyline: each skyline as pinned, the whole picture drawn; the wrong size refused") {
        const std::pair <demoscene::skyline, std::uint32_t> pins[] = {
            {demoscene::skyline::city_at_night, 0x523fe1c5},
            {demoscene::skyline::mountains_under_a_sun, 0x9115a739},
            {demoscene::skyline::block_and_spire, 0x6dbdd308}};
        for (const auto& [which, hash] : pins) {
            bytes picture(skyline_entries, 0xff);
            demoscene::draw_skyline(which, picture);
            bytes over_zero(skyline_entries, 0);
            demoscene::draw_skyline(which, over_zero);
            CHECK(picture == over_zero);
            CHECK(fnv1a(picture) == hash);
        }
        bytes short_picture(skyline_entries - 1, 0);
        CHECK_THROWS_AS(demoscene::draw_skyline(demoscene::skyline::city_at_night, short_picture),
                        std::invalid_argument);
        bytes screen(screen_entries, 0);
        CHECK_THROWS_AS(demoscene::draw_skyline(demoscene::skyline::city_at_night, screen), std::invalid_argument);
    }

    TEST_CASE("mosaic_scenes: each scene as pinned at 0 and 1.5 s, the whole picture drawn; the wrong size refused") {
        // The title's font comes from the application
        demoscene::test::launcher_run run({});
        const demoscene::mosaic_scenes scenes;
        struct pin {
            demoscene::mosaic_scene which;
            float time;
            std::uint32_t hash;
        };
        const pin pins[] = {
            {demoscene::mosaic_scene::copper_title, 0.0f, 0xd3adf0ae},
            {demoscene::mosaic_scene::copper_title, 1.5f, 0x6cb97244},
            {demoscene::mosaic_scene::ring_plasma, 0.0f, 0x4fe41db9},
            {demoscene::mosaic_scene::ring_plasma, 1.5f, 0x5a55d6a2},
            {demoscene::mosaic_scene::ball_over_floor, 0.0f, 0x7c57a4c5},
            {demoscene::mosaic_scene::ball_over_floor, 1.5f, 0xf888717c},
            {demoscene::mosaic_scene::spiral_glow, 0.0f, 0x36fc9b58},
            {demoscene::mosaic_scene::spiral_glow, 1.5f, 0x97b73862}};
        for (const pin& p : pins) {
            // The whole picture is drawn: what was there before does not show
            bytes picture(screen_entries, 0xff);
            scenes.draw(p.which, p.time, picture);
            bytes over_zero(screen_entries, 0);
            scenes.draw(p.which, p.time, over_zero);
            CHECK(picture == over_zero);
            CHECK(fnv1a(picture) == p.hash);
        }
        bytes short_picture(screen_entries - 1, 0);
        CHECK_THROWS_AS(scenes.draw(demoscene::mosaic_scene::copper_title, 0.0f, short_picture), std::invalid_argument);
        // A row too many: whole rows, and still not a screen
        bytes long_picture(screen_entries + demoscene::screen_width, 0);
        CHECK_THROWS_AS(scenes.draw(demoscene::mosaic_scene::copper_title, 0.0f, long_picture), std::invalid_argument);
    }

    TEST_CASE("warp_pictures: each picture as pinned, the whole picture drawn; the wrong size refused") {
        // The titles' font comes from the application
        demoscene::test::launcher_run run({});
        const demoscene::warp_pictures pictures;
        const std::pair <demoscene::warp_picture, std::uint32_t> pins[] = {
            {demoscene::warp_picture::copper_title, 0x329fa2b1},
            {demoscene::warp_picture::floor_under_sky, 0x7f40471d},
            {demoscene::warp_picture::grid, 0xd9aecea5}};
        for (const auto& [which, hash] : pins) {
            bytes picture(screen_entries, 0xff);
            pictures.draw(which, picture);
            bytes over_zero(screen_entries, 0);
            pictures.draw(which, over_zero);
            CHECK(picture == over_zero);
            CHECK(fnv1a(picture) == hash);
        }
        bytes short_picture(screen_entries - 1, 0);
        CHECK_THROWS_AS(pictures.draw(demoscene::warp_picture::grid, short_picture), std::invalid_argument);
        // A row too many: whole rows, and still not a screen
        bytes long_picture(screen_entries + demoscene::screen_width, 0);
        CHECK_THROWS_AS(pictures.draw(demoscene::warp_picture::grid, long_picture), std::invalid_argument);
    }
}
