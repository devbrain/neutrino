//
// The RETRO library's lines, fire lines and blurs, against what the library drew.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <raster/retro_gfx.hh>
#include <runtime/glibc_random.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::lib::retro_gfx") {
    TEST_CASE("RETRO's 8-pixel blur clamps at the edges, and its fire line draws a random number a pixel shown") {
        // What the library's RETRO_Blur(RETRO_BLUR_8, 3) and RETRO_DrawFireLine made of these screens
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const auto at = [&screen](int x, int y) -> std::uint8_t& {
            return screen[static_cast <std::size_t>(y * 320 + x)];
        };
        at(0, 0) = 80;
        at(319, 0) = 160;
        at(0, 239) = 200;
        at(319, 239) = 240;
        at(100, 238) = 96;
        demoscene::retro_gfx::blur_8(screen, 3);
        const std::vector <std::array <int, 3>> blurred{
            {0, 0, 7}, {318, 0, 17}, {319, 0, 19}, {99, 236, 9}, {100, 236, 10}, {101, 236, 10}, {102, 236, 1},
            {0, 237, 47}, {1, 237, 27}, {2, 237, 3}, {99, 237, 9}, {100, 237, 10}, {101, 237, 10}, {102, 237, 1},
            {318, 237, 27}, {319, 237, 60}, {0, 238, 97}, {1, 238, 59}, {2, 238, 4}, {99, 238, 9}, {100, 238, 1},
            {318, 238, 57}, {319, 238, 124}, {0, 239, 122}, {1, 239, 42}, {2, 239, 12}, {3, 239, 1}, {318, 239, 87},
            {319, 239, 179}};
        CHECK(lit_pixels(screen, 320) == blurred);

        std::fill(screen.begin(), screen.end(), std::uint8_t{0});
        demoscene::glibc_random random;
        demoscene::retro_gfx::draw_fire_line(screen, -5, 10, 5, 10, 10, 50, random);
        demoscene::retro_gfx::draw_fire_line(screen, 316, 236, 324, 244, 100, 20, random);
        demoscene::retro_gfx::draw_fire_line(screen, 3, 2, 1, -4, 30, 9, random);
        const std::vector <std::array <int, 3>> lines{
            {3, 0, 33}, {3, 1, 35}, {3, 2, 34}, {0, 10, 52}, {1, 10, 29}, {2, 10, 49}, {3, 10, 49}, {4, 10, 55},
            {5, 10, 19}, {316, 236, 106}, {317, 237, 115}, {318, 238, 105}, {319, 239, 111}};
        CHECK(lit_pixels(screen, 320) == lines);
        CHECK(retro_below(random, 1000) == 513);       // the library's next random number: none drawn off the screen
    }

    TEST_CASE("RETRO's lines and blurs throw for a buffer shorter than the library's screen") {
        std::vector <std::uint8_t> screen(320 * 239, 0);
        demoscene::glibc_random random;
        CHECK_THROWS_AS(demoscene::retro_gfx::draw_line(screen, 0, 0, 10, 10, 1), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_gfx::draw_fire_line(screen, 0, 0, 10, 10, 1, 2, random),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_gfx::blur_4(screen, 3), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_gfx::blur_8(screen, 3), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_gfx::blur_8(screen, 3, demoscene::retro_gfx::blur_edges::wrap),
                        std::invalid_argument);
        CHECK(std::all_of(screen.begin(), screen.end(), [](std::uint8_t v) { return v == 0; }));
        demoscene::glibc_random fresh;
        CHECK(retro_below(random, 1000) == retro_below(fresh, 1000));   // none drawn
        CHECK_NOTHROW(demoscene::retro_gfx::draw_line(screen, 0, 0, 10, 10, 1, 320, 239));
    }

    TEST_CASE("RETRO's line on a screen of another size draws the library's pixels on it, and no others") {
        // lines off the right and the bottom of a 60x10 screen: what the 320x240 one gets there
        const std::array <std::array <int, 4>, 3> lines{{{55, 2, 64, 5}, {3, 8, 3, 14}, {-2, 0, 70, 9}}};
        std::vector <std::uint8_t> small(60 * 10, 0);
        std::vector <std::uint8_t> screen(320 * 240, 0);
        std::uint8_t color = 1;
        for (const auto& [x1, y1, x2, y2] : lines) {
            demoscene::retro_gfx::draw_line(small, x1, y1, x2, y2, color, 60, 10);
            demoscene::retro_gfx::draw_line(screen, x1, y1, x2, y2, color);
            ++color;
        }
        int lit = 0;
        for (std::size_t y = 0; y < 10; ++y) {
            for (std::size_t x = 0; x < 60; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(small[y * 60 + x] == screen[y * 320 + x]);
                lit += small[y * 60 + x] != 0 ? 1 : 0;
            }
        }
        CHECK(lit > 20);
        CHECK_THROWS_AS(demoscene::retro_gfx::draw_line(small, 0, 0, 1, 1, 1, 60, 11), std::invalid_argument);
    }
}
