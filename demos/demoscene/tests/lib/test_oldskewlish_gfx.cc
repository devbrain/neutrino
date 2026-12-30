//
// Pierre-Jean Turpeau's framework: its discs, outlines and sprites, against what the framework
// drew.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include <pictures/picture.hh>
#include <raster/oldskewlish_gfx.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::lib::oldskewlish_gfx") {
    namespace gfx = demoscene::oldskewlish_gfx;

    // The expected pixels are what the framework's own functions drew on the same calls
    TEST_CASE("Turpeau's discs and outlines draw what his framework draws, clipped to the screen") {
        std::vector <std::uint8_t> screen(320 * 200, 0);
        gfx::draw_circle(screen, 3, 0, 3, 5);       // the middle row is not drawn on row 0
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {0, 1, 5}, {1, 1, 5}, {2, 1, 5}, {3, 1, 5}, {4, 1, 5}, {5, 1, 5}, {6, 1, 5}, {2, 2, 5}, {3, 2, 5},
            {4, 2, 5}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle(screen, 318, 198, 3, 6);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {317, 196, 6}, {318, 196, 6}, {319, 196, 6}, {315, 197, 6}, {316, 197, 6}, {317, 197, 6},
            {318, 197, 6}, {319, 197, 6}, {315, 198, 6}, {316, 198, 6}, {317, 198, 6}, {318, 198, 6},
            {319, 198, 6}, {315, 199, 6}, {316, 199, 6}, {317, 199, 6}, {318, 199, 6}, {319, 199, 6}});
        std::ranges::fill(screen, std::uint8_t{0});
        std::fill_n(screen.begin() + 50 * 320 + 40, 10, std::uint8_t{250});
        gfx::add_circle(screen, 45, 50, 2, 9, 252);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {43, 49, 9}, {44, 49, 9}, {45, 49, 9}, {46, 49, 9}, {47, 49, 9}, {40, 50, 250}, {41, 50, 250},
            {42, 50, 250}, {43, 50, 252}, {44, 50, 252}, {45, 50, 252}, {46, 50, 252}, {47, 50, 252},
            {48, 50, 250}, {49, 50, 250}, {43, 51, 9}, {44, 51, 9}, {45, 51, 9}, {46, 51, 9}, {47, 51, 9}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle_outline(screen, 1, 2, 4, 7);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {4, 0, 7}, {5, 1, 7}, {5, 2, 7}, {5, 3, 7}, {4, 4, 7}, {3, 5, 7}, {0, 6, 7}, {1, 6, 7}, {2, 6, 7}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle(screen, 100, 201, 3, 4);   // centred below the screen: its top rows only
        gfx::add_circle(screen, 10, 202, 4, 9, 255);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {9, 199, 9}, {10, 199, 9}, {11, 199, 9}, {99, 199, 4}, {100, 199, 4}, {101, 199, 4}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle(screen, -10, 50, 3, 1);
        gfx::draw_circle(screen, 330, 50, 3, 1);
        gfx::add_circle(screen, 160, -10, 3, 1, 255);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 200);
    }

    TEST_CASE("Turpeau's quadratic sprites are his framework's") {
        const demoscene::picture brush = gfx::quadratic_sprite(24, 24, 32, 0, 0);
        REQUIRE(brush.pixels.size() == 24u * 24u);
        CHECK(brush.pixels[12 * 24 + 12] == 32);
        CHECK(std::vector <std::uint8_t>(brush.pixels.begin() + 12 * 24, brush.pixels.begin() + 13 * 24) ==
              std::vector <std::uint8_t>{0, 2, 5, 8, 10, 13, 16, 18, 21, 24, 26, 29, 32, 29, 26, 24, 21, 18, 16, 13,
                                         10, 8, 5, 2});
        CHECK(std::vector <std::uint8_t>(brush.pixels.begin() + 5 * 24, brush.pixels.begin() + 6 * 24) ==
              std::vector <std::uint8_t>{0, 0, 0, 1, 3, 5, 7, 9, 10, 11, 12, 13, 13, 13, 12, 11, 10, 9, 7, 5, 3, 1, 0,
                                         0});
        int sum = 0;
        for (const std::uint8_t p : brush.pixels) {
            sum += p;
        }
        CHECK(sum == 4632);
        const demoscene::picture smoothed = gfx::quadratic_sprite(6, 4, 40, 1, 1);
        CHECK(smoothed.width == 6);
        CHECK(smoothed.height == 4);
        CHECK(smoothed.pixels == std::vector <std::uint8_t>{0, 0, 0, 0, 0, 0, 0, 0, 40, 40, 40, 0,
                                                            0, 0, 40, 40, 40, 0, 0, 0, 40, 40, 40, 0});

    }
}
