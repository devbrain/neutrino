//
// oldskewlish's circle steps and the mirrorings its circles and ellipses share.
//
#include <doctest/doctest.h>

#include <array>
#include <vector>

#include <raster/circles.hh>

namespace {

/// A step as three numbers, for comparing.
using step = std::array <int, 3>;

std::vector <step> steps_of(int radius) {
    std::vector <step> found;
    for (const demoscene::circle_step s : demoscene::oldskewlish_circle_steps(radius)) {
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
}
