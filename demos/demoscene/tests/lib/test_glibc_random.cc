//
// glibc's rand(), and RETRO's and oldskewlish's random numbers made from it.
//
#include <doctest/doctest.h>

#include <cstdlib>

#include <runtime/glibc_random.hh>

TEST_SUITE("demoscene::lib::glibc_random") {
    TEST_CASE("glibc's rand(), here from seed 1; RETRO's RAND, its fraction of the max, and RANDOM(n) from it") {
        demoscene::glibc_random random;
        for (const int want : {1804289383, 846930886, 1681692777, 1714636915, 1957747793, 424238335, 719885386,
                               1649760492, 596516649, 1189641421}) {
            CHECK(random.rand() == want);
        }
        demoscene::glibc_random fives;
        for (const int want : {4, 1, 3, 3, 4, 0, 1, 3, 1, 2, 2, 3}) {
            CHECK(random_scaled(fives, 5) == want);
        }
        demoscene::glibc_random unit;
        CHECK(random_unit(unit) == doctest::Approx(1804289383.0 / 2147483647.0).epsilon(1e-6));
#ifdef __GLIBC__
        demoscene::glibc_random ours;
        std::srand(1);
        bool same = true;
        for (int i = 0; i < 100000 && same; ++i) {
            same = ours.rand() == std::rand();
        }
        CHECK(same);
        CHECK(demoscene::glibc_random::max == RAND_MAX);
#endif
        // RAND_MAX of glibc, which RETRO's and oldskewlish's programs divide by
        CHECK(demoscene::glibc_random::max == 2147483647);
    }

    TEST_CASE("oldskewlish's GetIntRandomValue and GetFloatRandomValue from rand(), from seed 1") {
        // rand(): 1804289383, 846930886, 1681692777, 1714636915
        demoscene::glibc_random ints;
        CHECK(demoscene::random_between(ints, 0, 9) == 8);       // 1804289383 / 214748364
        CHECK(demoscene::random_between(ints, 0, 9) == 3);
        CHECK(demoscene::random_between(ints, -5, 5) == 3);      // -5 + 1681692777 / 195225786
        CHECK(demoscene::random_between(ints, 7, 7) == 7);
        demoscene::glibc_random floats;
        CHECK(demoscene::random_between(floats, -1.0f, 1.0f) ==
              doctest::Approx(-1.0 + 2.0 * 1804289383.0 / 2147483647.0).epsilon(1e-6));
        CHECK(demoscene::random_between(floats, 10.0f, 20.0f) ==
              doctest::Approx(10.0 + 10.0 * 846930886.0 / 2147483647.0).epsilon(1e-6));
        demoscene::glibc_random below;
        CHECK(demoscene::random_scaled(below, 2.0f) == doctest::Approx(2.0 * 1804289383.0 / 2147483647.0));
    }

    TEST_CASE("random_below: C's rand() % n, from seed 1") {
        // rand(): 1804289383, 846930886, 1681692777, 1714636915
        demoscene::glibc_random g;
        CHECK(demoscene::random_below(g, 450) == 1804289383 % 450);
        CHECK(demoscene::random_below(g, 10) == 6);
        CHECK(demoscene::random_below(g, 1) == 0);
        CHECK(demoscene::random_below(g, 1000) == 915);
    }
}
