//
// Turbo Pascal's random numbers, and DOS's time of day.
//
#include <doctest/doctest.h>

#include <runtime/turbo_pascal.hh>

TEST_SUITE("demoscene::lib::turbo_pascal") {
    using demoscene::time_of_day;

    TEST_CASE("Random steps RandSeed by 134775813 and 1, and takes 0 to range - 1 from its top bits") {
        demoscene::turbo_pascal_random r;
        CHECK(r.random(100) == 0);          // RandSeed 1: 100 / 2^32 is 0
        CHECK(r.random(100) == 3);          // RandSeed 134775814
        CHECK(r.random(0) == 0);            // steps it all the same
        demoscene::turbo_pascal_random same;
        for (int i = 0; i < 3; ++i) {
            static_cast <void>(same.random(7));
        }
        CHECK(r.random(65535) == same.random(65535));
        r.set_seed(0x00000c00);
        CHECK(r.random(100) == 39);
        r.set_seed(0x01320c00);
        CHECK(r.random(100) == 20);
        CHECK(r.random(320) == 224);
        r.set_seed(0xffffffff);             // the step wraps at 32 bits: 2^32 - 134775812
        CHECK(r.random(65535) == 63478);
    }

    TEST_CASE("the time of day is 12:00:00.00 and 1/70 s a retrace on, its hundredths truncated") {
        CHECK(demoscene::time_of_day_after(0) == time_of_day{12, 0, 0, 0});
        CHECK(demoscene::time_of_day_after(1) == time_of_day{12, 0, 0, 1});
        CHECK(demoscene::time_of_day_after(69) == time_of_day{12, 0, 0, 98});
        CHECK(demoscene::time_of_day_after(105) == time_of_day{12, 0, 1, 50});
        CHECK(demoscene::time_of_day_after(70 * 60 - 1) == time_of_day{12, 0, 59, 98});
        CHECK(demoscene::time_of_day_after(70 * 3600) == time_of_day{13, 0, 0, 0});
        CHECK(demoscene::time_of_day_after(70ull * 3600 * 12) == time_of_day{0, 0, 0, 0});
        CHECK(demoscene::time_of_day_after(70ull * 3600 * 36 + 70 * 61 + 35) == time_of_day{0, 1, 1, 50});
    }

    TEST_CASE("Randomize's seed is the hour and minute in its low word, the second and hundredths in its high") {
        CHECK(demoscene::randomize_seed(time_of_day{12, 0, 0, 0}) == 0x00000c00u);
        CHECK(demoscene::randomize_seed(time_of_day{12, 0, 1, 50}) == 0x01320c00u);
        CHECK(demoscene::randomize_seed(time_of_day{23, 59, 59, 99}) == 0x3b63173bu);
    }
}
