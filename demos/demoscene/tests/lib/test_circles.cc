//
// oldskewlish's circle steps, the mirrorings its circles and ellipses share, and its discs,
// outlines and sprites against what the framework drew.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include <pictures/picture.hh>
#include <raster/circles.hh>

#include "../harness.hh"

namespace {

/// A step as three numbers, for comparing.
using step = std::array <int, 3>;

std::vector <step> steps_of(int radius) {
    std::vector <step> found;
    for (const demoscene::circle_step s : demoscene::bresenham_circle_steps(radius)) {
        found.push_back({s.x, s.y, s.stepped_down ? 1 : 0});
    }
    return found;
}

} // namespace

TEST_SUITE("demoscene::lib::circles") {
    TEST_CASE("the circle steps go from (0, r) to the first point whose x is not below its y") {
        CHECK(steps_of(5) == std::vector <step>{{0, 5, 0}, {1, 5, 0}, {2, 5, 0}, {3, 4, 1}, {4, 3, 1}});
        CHECK(steps_of(2) == std::vector <step>{{0, 2, 0}, {1, 2, 0}, {2, 1, 1}});
        // Radii where each step of the decision, across or down, shows in the steps
        CHECK(steps_of(4) == std::vector <step>{{0, 4, 0}, {1, 4, 0}, {2, 3, 1}, {3, 2, 1}});
        CHECK(steps_of(9) == std::vector <step>{{0, 9, 0}, {1, 9, 0}, {2, 9, 0}, {3, 8, 1}, {4, 8, 0}, {5, 7, 1},
                                              {6, 6, 1}});
        CHECK(steps_of(13) == std::vector <step>{{0, 13, 0}, {1, 13, 0}, {2, 13, 0}, {3, 13, 0}, {4, 12, 1},
                                              {5, 12, 0}, {6, 11, 1}, {7, 11, 0}, {8, 10, 1}, {9, 9, 1}});
        CHECK(steps_of(19) == std::vector <step>{{0, 19, 0}, {1, 19, 0}, {2, 19, 0}, {3, 19, 0}, {4, 19, 0},
                                              {5, 18, 1}, {6, 18, 0}, {7, 18, 0}, {8, 17, 1}, {9, 17, 0},
                                              {10, 16, 1}, {11, 15, 1}, {12, 14, 1}, {13, 13, 1}});
        CHECK(steps_of(1) == std::vector <step>{{0, 1, 0}, {1, 0, 1}});
        CHECK(steps_of(0) == std::vector <step>{{0, 0, 0}});
        CHECK(steps_of(-1) == std::vector <step>{{0, -1, 0}});
    }

    TEST_CASE("plot_mirrored gives the four mirrorings, the row below first, left before right") {
        std::vector <std::array <int, 2>> plotted;
        demoscene::plot_mirrored(10, 20, 3, 4, [&plotted](int x, int y) { plotted.push_back({x, y}); });
        CHECK(plotted == std::vector <std::array <int, 2>>{{7, 24}, {13, 24}, {7, 16}, {13, 16}});
    }

    TEST_CASE("fill_mirrored_rows clips the rows to the screen, and gives a row at y 0 twice") {
        std::vector <std::array <int, 3>> rows;
        const auto row = [&rows](int left, int y, int length) { rows.push_back({left, y, length}); };
        demoscene::fill_mirrored_rows(10, 20, 3, 4, 320, 200, row);
        CHECK(rows == std::vector <std::array <int, 3>>{{7, 24, 7}, {7, 16, 7}});
        rows.clear();
        demoscene::fill_mirrored_rows(1, 198, 5, 0, 320, 200, row);
        CHECK(rows == std::vector <std::array <int, 3>>{{0, 198, 7}, {0, 198, 7}});
        rows.clear();
        demoscene::fill_mirrored_rows(318, 2, 4, 3, 320, 200, row);
        CHECK(rows == std::vector <std::array <int, 3>>{{314, 5, 6}});     // the row above is off the screen
        rows.clear();
        demoscene::fill_mirrored_rows(-10, 50, 4, 1, 320, 200, row);
        CHECK(rows.empty());                                                 // left of the screen
    }

    // The expected pixels are what the framework's own functions drew on the same calls
    TEST_CASE("Turpeau's discs and outlines draw what his framework draws, clipped to the screen") {
        std::vector <std::uint8_t> screen(320 * 200, 0);
        demoscene::fill_circle(screen, 3, 0, 3, 5);       // the middle row is not drawn on row 0
        CHECK(demoscene::test::lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {0, 1, 5}, {1, 1, 5}, {2, 1, 5}, {3, 1, 5}, {4, 1, 5}, {5, 1, 5}, {6, 1, 5}, {2, 2, 5}, {3, 2, 5},
            {4, 2, 5}});
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::fill_circle(screen, 318, 198, 3, 6);
        CHECK(demoscene::test::lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {317, 196, 6}, {318, 196, 6}, {319, 196, 6}, {315, 197, 6}, {316, 197, 6}, {317, 197, 6},
            {318, 197, 6}, {319, 197, 6}, {315, 198, 6}, {316, 198, 6}, {317, 198, 6}, {318, 198, 6},
            {319, 198, 6}, {315, 199, 6}, {316, 199, 6}, {317, 199, 6}, {318, 199, 6}, {319, 199, 6}});
        std::ranges::fill(screen, std::uint8_t{0});
        std::fill_n(screen.begin() + 50 * 320 + 40, 10, std::uint8_t{250});
        demoscene::add_circle(screen, 45, 50, 2, 9, 252);
        CHECK(demoscene::test::lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {43, 49, 9}, {44, 49, 9}, {45, 49, 9}, {46, 49, 9}, {47, 49, 9}, {40, 50, 250}, {41, 50, 250},
            {42, 50, 250}, {43, 50, 252}, {44, 50, 252}, {45, 50, 252}, {46, 50, 252}, {47, 50, 252},
            {48, 50, 250}, {49, 50, 250}, {43, 51, 9}, {44, 51, 9}, {45, 51, 9}, {46, 51, 9}, {47, 51, 9}});
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::draw_circle_outline(screen, 1, 2, 4, 7);
        CHECK(demoscene::test::lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {4, 0, 7}, {5, 1, 7}, {5, 2, 7}, {5, 3, 7}, {4, 4, 7}, {3, 5, 7}, {0, 6, 7}, {1, 6, 7}, {2, 6, 7}});
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::fill_circle(screen, 100, 201, 3, 4);   // centred below the screen: its top rows only
        demoscene::add_circle(screen, 10, 202, 4, 9, 255);
        CHECK(demoscene::test::lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {9, 199, 9}, {10, 199, 9}, {11, 199, 9}, {99, 199, 4}, {100, 199, 4}, {101, 199, 4}});
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::fill_circle(screen, -10, 50, 3, 1);
        demoscene::fill_circle(screen, 330, 50, 3, 1);
        demoscene::add_circle(screen, 160, -10, 3, 1, 255);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 200);
    }

    TEST_CASE("Turpeau's radial sprites are his framework's") {
        const demoscene::picture brush = demoscene::radial_sprite(24, 24, 32, 0, 0);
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
        const demoscene::picture smoothed = demoscene::radial_sprite(6, 4, 40, 1, 1);
        CHECK(smoothed.width == 6);
        CHECK(smoothed.height == 4);
        CHECK(smoothed.pixels == std::vector <std::uint8_t>{0, 0, 0, 0, 0, 0, 0, 0, 40, 40, 40, 0,
                                                            0, 0, 40, 40, 40, 0, 0, 0, 40, 40, 40, 0});

    }
}
