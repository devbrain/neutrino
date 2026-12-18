#include <doctest/doctest.h>

#include <neutrino/video/sprite/sprite_def.hh>

#include <optional>
#include <utility>
#include <vector>

using namespace neutrino;

TEST_SUITE("neutrino::video sprite_def") {
    TEST_CASE("origin_for picks the pivot for each rule") {
        CHECK(origin_for(sprite_origin_rule::top_left, dim{16, 8}).x == 0);
        CHECK(origin_for(sprite_origin_rule::top_left, dim{16, 8}).y == 0);
        CHECK(origin_for(sprite_origin_rule::center, dim{16, 8}).x == 8);
        CHECK(origin_for(sprite_origin_rule::center, dim{16, 8}).y == 4);
        CHECK(origin_for(sprite_origin_rule::bottom_center, dim{16, 8}).x == 8);
        CHECK(origin_for(sprite_origin_rule::bottom_center, dim{16, 8}).y == 8);
    }

    TEST_CASE("expand_grid slices row-major with derived counts and rule origins") {
        SUBCASE("explicit columns, derived count from image height") {
            const sprite_grid g{16, 16, 4, 0, 0, 0, sprite_origin_rule::center};
            const auto v = expand_grid(g, dim{64, 32}); // 4 cols x 2 rows
            REQUIRE(v.size() == 8);
            CHECK(v[0].name == "0");
            CHECK(v[0].src.x == 0);
            CHECK(v[0].src.y == 0);
            CHECK(v[0].src.w == 16);
            CHECK(v[5].name == "5");         // row 1, col 1
            CHECK(v[5].src.x == 16);
            CHECK(v[5].src.y == 16);
            CHECK(v[0].origin.x == 8);        // center of a 16x16 cell
            CHECK(v[0].origin.y == 8);
        }

        SUBCASE("columns and count both derived from the image") {
            const auto v = expand_grid(sprite_grid{16, 16}, dim{64, 32});
            CHECK(v.size() == 8);            // 4x2
        }

        SUBCASE("margin and spacing shift the cell rects") {
            const sprite_grid g{16, 16, 2, 2, /*margin=*/1, /*spacing=*/2, sprite_origin_rule::top_left};
            const auto v = expand_grid(g, dim{36, 20});
            REQUIRE(v.size() == 2);
            CHECK(v[0].src.x == 1);          // margin
            CHECK(v[1].src.x == 1 + 16 + 2); // margin + cell + spacing == 19
        }

        SUBCASE("a zero cell size yields nothing") {
            CHECK(expand_grid(sprite_grid{0, 16, 1, 1}, dim{64, 64}).empty());
        }
    }
}
