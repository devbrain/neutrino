//
// The ports' scrolls and stretches: rows, bitmaps and screens moved along themselves.
//
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <stdexcept>
#include <vector>

#include <raster/scroll.hh>

TEST_SUITE("demoscene::lib::scroll") {
    TEST_CASE("scroll_left moves the elements towards the front; the last keep theirs") {
        std::array <int, 6> row{};
        std::iota(row.begin(), row.end(), 0);
        demoscene::scroll_left(row, 2);
        CHECK(row == std::array <int, 6>{2, 3, 4, 5, 4, 5});
        demoscene::scroll_left(row, 0);
        CHECK(row == std::array <int, 6>{2, 3, 4, 5, 4, 5});
        demoscene::scroll_left(row, row.size());
        CHECK(row == std::array <int, 6>{2, 3, 4, 5, 4, 5});
        CHECK_THROWS_AS(demoscene::scroll_left(row, row.size() + 1), std::out_of_range);

        // A screen of 3x3 scrolled up a row, and a bitmap of columns moved a column on
        std::vector <std::uint8_t> screen{1, 2, 3, 4, 5, 6, 7, 8, 9};
        demoscene::scroll_left(screen, 3);
        CHECK(screen == std::vector <std::uint8_t>{4, 5, 6, 7, 8, 9, 7, 8, 9});
        std::array <std::array <bool, 2>, 3> columns{{{true, false}, {false, true}, {true, true}}};
        demoscene::scroll_left(columns, 1);
        CHECK(columns == std::array <std::array <bool, 2>, 3>{{{false, true}, {true, true}, {true, true}}});
        // Part of a row: its first element stays
        std::array <int, 5> part{0, 1, 2, 3, 4};
        demoscene::scroll_left(std::span(part).subspan(1), 1);
        CHECK(part == std::array <int, 5>{0, 2, 3, 4, 4});
    }

    TEST_CASE("scroll_right moves the elements towards the back; the first keep theirs") {
        std::array <int, 5> row{0, 1, 2, 3, 4};
        demoscene::scroll_right(row, 1);
        CHECK(row == std::array <int, 5>{0, 0, 1, 2, 3});
        demoscene::scroll_right(row, 3);
        CHECK(row == std::array <int, 5>{0, 0, 1, 0, 0});
        CHECK_THROWS_AS(demoscene::scroll_right(row, 6), std::out_of_range);
    }

    TEST_CASE("stretch_rows moves its pen by each row's step and draws the rows that step down") {
        constexpr std::array <int, 5> steps{2, 0, 3, -1, 1};
        std::vector <std::array <int, 3>> drawn;
        demoscene::stretch_rows(5, 10, [&steps](int y) { return steps[static_cast <std::size_t>(y)]; },
                                [&drawn](int y, int pen, int by) { drawn.push_back({y, pen, by}); });
        CHECK(drawn == std::vector <std::array <int, 3>>{{0, 12, 2}, {2, 15, 3}, {4, 16, 1}});
    }
}
