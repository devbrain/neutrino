//
// Passes over palette indices: runs clipped to a size, tables, gathers, row copies and the fires'
// four-tap means.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

#include <raster/pixel_passes.hh>

using bytes = std::vector <std::uint8_t>;

TEST_SUITE("demoscene::lib::pixel_passes") {
    TEST_CASE("clip_run: first to end held to 0 to size; empty where nothing is left") {
        const demoscene::clipped_run <int> inside = demoscene::clip_run(2, 5, 8);
        CHECK(inside.first == 2);
        CHECK(inside.end == 5);
        CHECK_FALSE(inside.empty());
        const demoscene::clipped_run <int> both = demoscene::clip_run(-3, 11, 8);
        CHECK(both.first == 0);
        CHECK(both.end == 8);
        CHECK(demoscene::clip_run(8, 12, 8).empty());
        CHECK(demoscene::clip_run(-5, 0, 8).empty());
        CHECK(demoscene::clip_run(4, 4, 8).empty());
        CHECK(demoscene::clip_run(6, 2, 8).empty());
        const demoscene::clipped_run <long long> wide = demoscene::clip_run(-1LL, 5000000000LL, 320LL);
        CHECK(wide.first == 0);
        CHECK(wide.end == 320);
    }

    TEST_CASE("the tables: 0.7 in 16.16 truncated, and a decay that stops at 0") {
        constexpr demoscene::index_table seven_tenths = demoscene::attenuate_table(7, 10);
        CHECK(seven_tenths[0] == 0);
        CHECK(seven_tenths[1] == 0);
        CHECK(seven_tenths[10] == 6);           // 10 · 45875 >> 16 is 6.99..., truncated
        CHECK(seven_tenths[255] == 178);
        CHECK_THROWS_AS(static_cast <void>(demoscene::attenuate_table(1, 0)), std::invalid_argument);
        CHECK_THROWS_AS(static_cast <void>(demoscene::attenuate_table(11, 10)), std::invalid_argument);
        CHECK_THROWS_AS(static_cast <void>(demoscene::attenuate_table(-1, 10)), std::invalid_argument);
        constexpr demoscene::index_table less_three = demoscene::decay_table(3);
        CHECK(less_three[0] == 0);
        CHECK(less_three[3] == 0);
        CHECK(less_three[4] == 1);
        CHECK(less_three[255] == 252);
        CHECK(demoscene::decay_table(0)[200] == 200);
        CHECK_THROWS_AS(static_cast <void>(demoscene::decay_table(-1)), std::invalid_argument);
        bytes pixels{0, 10, 255, 4};
        demoscene::remap_indices(pixels, less_three);
        CHECK(pixels == bytes{0, 7, 252, 1});
    }

    TEST_CASE("gather looks each pixel up at its offset, and refuses a map too short or reaching past") {
        bytes dst(4, 0);
        const std::vector <std::uint16_t> offsets{3, 0, 0, 2};
        const bytes source{9, 8, 7, 6};
        demoscene::gather(dst, offsets, source);
        CHECK(dst == bytes{6, 9, 9, 7});
        const std::vector <std::uint16_t> short_map{0, 1, 2};
        CHECK_THROWS_AS(demoscene::gather(dst, short_map, source), std::invalid_argument);
        const std::vector <std::uint16_t> past{0, 1, 2, 4};
        CHECK_THROWS_AS(demoscene::gather(dst, past, source), std::out_of_range);
        CHECK(dst == bytes{6, 9, 9, 7});        // nothing written where it throws
        const std::vector <int> negative{0, -1, 0, 0};
        CHECK_THROWS_AS(demoscene::gather(dst, negative, source), std::out_of_range);
    }

    TEST_CASE("copy_rows copies as many rows as fit from the first row given") {
        const bytes from{1, 2, 3, 4, 5, 6};
        bytes to(9, 0);
        demoscene::copy_rows(to, from, 3, 1);
        CHECK(to == bytes{0, 0, 0, 1, 2, 3, 4, 5, 6});
        bytes lower(9, 0);
        demoscene::copy_rows(lower, from, 3, 2);
        CHECK(lower == bytes{0, 0, 0, 0, 0, 0, 1, 2, 3});
        demoscene::copy_rows(lower, from, 3, 5);
        CHECK(lower == bytes{0, 0, 0, 0, 0, 0, 1, 2, 3});
        bytes room(12, 0);
        const bytes backing{1, 2, 3, 4, 5, 6, 9, 9, 9};
        const std::span <const std::uint8_t> two_rows = std::span(backing).first(6);
        demoscene::copy_rows(room, two_rows, 3, 0);     // the source's two rows, no more
        CHECK(room == bytes{1, 2, 3, 4, 5, 6, 0, 0, 0, 0, 0, 0});
        CHECK_THROWS_AS(demoscene::copy_rows(to, from, 0, 0), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::copy_rows(to, from, 3, -1), std::invalid_argument);
    }

    TEST_CASE("mean4_in_place sums its taps, a tap off the screen 0, and stores the mean through the decay") {
        bytes pixels(12);
        for (std::size_t i = 0; i < pixels.size(); ++i) {
            pixels[i] = static_cast <std::uint8_t>(4 * i);
        }
        // A screen of 4x3: rows 1 and 2, columns 1 and 2, each mean a row up
        demoscene::mean4_in_place(pixels, 4,
                                  {.first_row = 1, .end_row = 3, .first_column = 1, .end_column = 3,
                                   .taps = {-1, 0, 1, 4}, .store = -4},
                                  [](int mean) { return mean; });
        CHECK(pixels == bytes{0, 24, 28, 12, 16, 27, 30, 28, 32, 36, 40, 44});

        // Every tap but one off the screen: 199 / 4, where a tap off it reading anything would
        // make the mean 50
        bytes alone{199, 0};
        demoscene::mean4_in_place(alone, 2, {.first_row = 0, .end_row = 1, .first_column = 0, .end_column = 1,
                                             .taps = {0, -1, -2, 7}, .store = 1},
                                  [](int mean) { return mean; });
        CHECK(alone == bytes{199, 49});

        // In place, a tap to the left reads the mean stored there already
        bytes row{4, 8, 12};
        demoscene::mean4_in_place(row, 3, {.first_row = 0, .end_row = 1, .first_column = 1, .end_column = 3,
                                           .taps = {-1, 0, 0, 0}},
                                  demoscene::less_one);
        CHECK(row == bytes{4, 6, 9});           // (4 + 24) / 4 - 1, then (6 + 36) / 4 - 1

        CHECK(demoscene::less_one(0) == 0);
        CHECK(demoscene::less_one(5) == 4);
        CHECK_THROWS_AS(demoscene::mean4_in_place(row, 3, {.first_row = 0, .end_row = 1, .first_column = 0,
                                                           .end_column = 1, .store = -1},
                                                  demoscene::less_one),
                        std::out_of_range);
        // A store past the end throws before any is written; so does a box off the screen
        CHECK_THROWS_AS(demoscene::mean4_in_place(row, 3, {.first_row = 0, .end_row = 1, .first_column = 0,
                                                           .end_column = 3, .store = 1},
                                                  demoscene::less_one),
                        std::out_of_range);
        CHECK(row == bytes{4, 6, 9});
        CHECK_THROWS_AS(demoscene::mean4_in_place(row, 3, {.first_row = 0, .end_row = 2, .first_column = 0,
                                                           .end_column = 1},
                                                  demoscene::less_one),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::mean4_in_place(row, 3, {.first_row = 0, .end_row = 1, .first_column = 0,
                                                           .end_column = 4},
                                                  demoscene::less_one),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::mean4_in_place(row, 0, {}, demoscene::less_one), std::invalid_argument);
        demoscene::mean4_in_place(row, 3, {.first_row = 1, .end_row = 1, .end_column = 3}, demoscene::less_one);
        CHECK(row == bytes{4, 6, 9});           // an empty box: nothing
    }
}
