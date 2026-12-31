//
// Turbo Pascal's random numbers, and DOS's time of day.
//
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>

#include <runtime/turbo_pascal.hh>

TEST_SUITE("demoscene::lib::turbo_pascal") {
    namespace tp = demoscene::turbo_pascal;
    using tp::time_of_day;

    TEST_CASE("Random steps RandSeed by 134775813 and 1, and takes 0 to range - 1 from its top bits") {
        tp::random_generator r;
        CHECK(r.random(100) == 0);          // RandSeed 1: 100 / 2^32 is 0
        CHECK(r.random(100) == 3);          // RandSeed 134775814
        CHECK(r.random(0) == 0);            // steps it all the same
        tp::random_generator same;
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

    TEST_CASE("Random with no range is RandSeed read as signed over 2^32, plus 1/2, as BP7 gave it") {
        // A program built with BP7 ({$N+}) from RandSeed 12345 wrote, a line a time, Random(3),
        // Random(5), Random(150), Random(120), then Trunc(Sqr(r)·120/8) of r := Random, a Real,
        // and RandSeed. The fourth reaches Random(5)'s 4; the fifth Random(3)'s and Random(5)'s 0,
        // and its seed is positive, r above 1/2
        struct line {
            int r3, r5, r150, r120, water;
            std::int32_t seed;
        };
        const line lines[] = {{1, 1, 11, 66, 0, -1573353766}, {1, 2, 11, 3, 2, -330181073},
                              {2, 1, 36, 94, 0, -2103565624}, {1, 4, 120, 93, 2, -495034763},
                              {0, 0, 105, 52, 6, 774019398}};
        tp::random_generator r;
        r.set_seed(12345);
        for (const line& l : lines) {
            CHECK(r.random(3) == l.r3);
            CHECK(r.random(5) == l.r5);
            CHECK(r.random(150) == l.r150);
            CHECK(r.random(120) == l.r120);
            const double real = r.random();
            CHECK(static_cast <int>(std::trunc(real * real * 120 / 8)) == l.water);
            CHECK(real == static_cast <double>(l.seed) / 4294967296.0 + 0.5);
        }
        tp::random_generator s;
        CHECK(s.next_seed() == 1);
        CHECK(s.next_seed() == 134775814);
        s.set_seed(0x80000000);             // steps to 0x80000001, -2^31 + 1 signed: just above 0
        CHECK(s.random() == 0.5 - 2147483647.0 / 4294967296.0);
        // 0x7ffffffe times 3645876429, the step's multiplier's inverse mod 2^32, steps to
        // 0x7fffffff, the highest signed seed: just below 1
        constexpr std::uint32_t before_highest = 0x7ffffffeu * 3645876429u;
        s.set_seed(before_highest);
        CHECK(s.next_seed() == 0x7fffffffu);
        s.set_seed(before_highest);
        CHECK(s.random() == 1 - 1 / 4294967296.0);
    }

    TEST_CASE("the time of day is 12:00:00.00 and 1/70 s a retrace on, its hundredths truncated") {
        CHECK(tp::time_of_day_after(0) == time_of_day{12, 0, 0, 0});
        CHECK(tp::time_of_day_after(1) == time_of_day{12, 0, 0, 1});
        CHECK(tp::time_of_day_after(69) == time_of_day{12, 0, 0, 98});
        CHECK(tp::time_of_day_after(105) == time_of_day{12, 0, 1, 50});
        CHECK(tp::time_of_day_after(70 * 60 - 1) == time_of_day{12, 0, 59, 98});
        CHECK(tp::time_of_day_after(70 * 3600) == time_of_day{13, 0, 0, 0});
        CHECK(tp::time_of_day_after(70ull * 3600 * 12) == time_of_day{0, 0, 0, 0});
        CHECK(tp::time_of_day_after(70ull * 3600 * 36 + 70 * 61 + 35) == time_of_day{0, 1, 1, 50});
    }

    TEST_CASE("Randomize's seed is the hour and minute in its low word, the second and hundredths in its high") {
        CHECK(tp::randomize_seed(time_of_day{12, 0, 0, 0}) == 0x00000c00u);
        CHECK(tp::randomize_seed(time_of_day{12, 0, 1, 50}) == 0x01320c00u);
        CHECK(tp::randomize_seed(time_of_day{23, 59, 59, 99}) == 0x3b63173bu);
    }
}
