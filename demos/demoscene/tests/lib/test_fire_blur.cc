//
// The RETRO library's fire: its fuel, fire lines and blurs, against what the library drew.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <raster/fire_blur.hh>
#include <runtime/glibc_random.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::lib::fire_blur") {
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
        using demoscene::blur_edges;
        demoscene::mean_blur(screen, demoscene::blur_8_taps, 3, blur_edges::clamp);
        const std::vector <std::array <int, 3>> blurred{
            {0, 0, 7}, {318, 0, 17}, {319, 0, 19}, {99, 236, 9}, {100, 236, 10}, {101, 236, 10}, {102, 236, 1},
            {0, 237, 47}, {1, 237, 27}, {2, 237, 3}, {99, 237, 9}, {100, 237, 10}, {101, 237, 10}, {102, 237, 1},
            {318, 237, 27}, {319, 237, 60}, {0, 238, 97}, {1, 238, 59}, {2, 238, 4}, {99, 238, 9}, {100, 238, 1},
            {318, 238, 57}, {319, 238, 124}, {0, 239, 122}, {1, 239, 42}, {2, 239, 12}, {3, 239, 1}, {318, 239, 87},
            {319, 239, 179}};
        CHECK(lit_pixels(screen, 320) == blurred);

        std::fill(screen.begin(), screen.end(), std::uint8_t{0});
        demoscene::glibc_random random;
        demoscene::draw_fire_line(screen, -5, 10, 5, 10, 10, 50, random);
        demoscene::draw_fire_line(screen, 316, 236, 324, 244, 100, 20, random);
        demoscene::draw_fire_line(screen, 3, 2, 1, -4, 30, 9, random);
        const std::vector <std::array <int, 3>> lines{
            {3, 0, 33}, {3, 1, 35}, {3, 2, 34}, {0, 10, 52}, {1, 10, 29}, {2, 10, 49}, {3, 10, 49}, {4, 10, 55},
            {5, 10, 19}, {316, 236, 106}, {317, 237, 115}, {318, 238, 105}, {319, 239, 111}};
        CHECK(lit_pixels(screen, 320) == lines);
        CHECK(random_scaled(random, 1000) == 513);       // the library's next random number: none drawn off the screen
    }

    TEST_CASE("RETRO's fire lines and blurs throw for a buffer shorter than the library's screen") {
        std::vector <std::uint8_t> screen(320 * 239, 0);
        demoscene::glibc_random random;
        CHECK_THROWS_AS(demoscene::draw_fire_line(screen, 0, 0, 10, 10, 1, 2, random),
                        std::invalid_argument);
        using demoscene::blur_edges;
        CHECK_THROWS_AS(demoscene::mean_blur(screen, demoscene::blur_4_taps, 3,
                                             blur_edges::clamp),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::mean_blur(screen, demoscene::blur_8_taps, 3, blur_edges::wrap),
                        std::invalid_argument);
        CHECK(std::all_of(screen.begin(), screen.end(), [](std::uint8_t v) { return v == 0; }));
        demoscene::glibc_random fresh;
        CHECK(random_scaled(random, 1000) == random_scaled(fresh, 1000));   // none drawn
    }

    TEST_CASE("RETRO's blur takes the mean of its taps, and of none it throws") {
        std::vector <std::uint8_t> screen(320 * 240, 0);
        screen[100 * 320 + 100] = 40;
        constexpr std::array <demoscene::blur_tap, 2> right_and_under{{{1, 0}, {0, 1}}};
        demoscene::mean_blur(screen, right_and_under, 1, demoscene::blur_edges::clamp);
        // (99, 100) reads it on its right, (100, 99) under it: 20 each, less 1
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{{100, 99, 19}, {99, 100, 19}});
        CHECK_THROWS_AS(demoscene::mean_blur(screen, {}, 1, demoscene::blur_edges::clamp),
                        std::invalid_argument);
    }

    TEST_CASE("RETRO's wrapped blur reads left of column 0 at column 255, as its unsigned remainder does") {
        using demoscene::blur_edges;
        using lit = std::vector <std::array <int, 3>>;
        // The pixel left and the one under, so each step along a row halves what it carries
        constexpr std::array <demoscene::blur_tap, 2> left_and_under{{{-1, 0}, {0, 1}}};
        std::vector <std::uint8_t> screen(320 * 240, 0);
        screen[5 * 320 + 255] = 40;
        std::vector <std::uint8_t> clamped = screen;
        demoscene::mean_blur(screen, left_and_under, 0, blur_edges::wrap);
        demoscene::mean_blur(clamped, left_and_under, 0, blur_edges::clamp);
        const lit above{{255, 4, 20}, {256, 4, 10}, {257, 4, 5}, {258, 4, 2}, {259, 4, 1}};
        lit wrapped = above;
        // (0, 5) reads (255, 5) before its turn comes, the row's 40 still there
        wrapped.insert(wrapped.end(), {{0, 5, 20}, {1, 5, 10}, {2, 5, 5}, {3, 5, 2}, {4, 5, 1}});
        CHECK(lit_pixels(screen, 320) == wrapped);
        CHECK(lit_pixels(clamped, 320) == above);
    }

    TEST_CASE("RETRO's fire fuel lights a column's bottom rows where its one random number is 0") {
        std::vector <std::uint8_t> fire(320 * 240, 0);
        demoscene::glibc_random random;
        demoscene::flare_bottom(fire, 10, 6, random);
        demoscene::glibc_random replay;
        std::size_t lit = 0;
        for (int x = 0; x < 320; ++x) {
            CAPTURE(x);
            const std::uint8_t expected = random_scaled(replay, 6) == 0 ? 255 : 0;
            lit += expected == 255 ? 1 : 0;
            CHECK(fire[static_cast <std::size_t>(229 * 320 + x)] == 0);
            CHECK(fire[static_cast <std::size_t>(230 * 320 + x)] == expected);
            CHECK(fire[static_cast <std::size_t>(239 * 320 + x)] == expected);
        }
        CHECK(lit > 0);
        CHECK(std::ranges::count(fire, std::uint8_t{255}) == static_cast <std::ptrdiff_t>(lit * 10));
        CHECK(random_scaled(random, 1000) == random_scaled(replay, 1000));     // one number a column
        CHECK_THROWS_AS(demoscene::flare_bottom(fire, 241, 6, random), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::flare_bottom(fire, -1, 6, random), std::invalid_argument);
    }
}
