//
// The RETRO library's random numbers: glibc's rand().
//
#include <doctest/doctest.h>

#include <cstdlib>

#include <retro_random.hh>

TEST_SUITE("demoscene::lib::retro_random") {
    TEST_CASE("the RETRO library's random numbers: glibc's rand(), here from seed 1; RAND, its fraction of the max") {
        demoscene::retro_random random;
        for (const int want : {1804289383, 846930886, 1681692777, 1714636915, 1957747793, 424238335, 719885386,
                               1649760492, 596516649, 1189641421}) {
            CHECK(random.rand() == want);
        }
        demoscene::retro_random fives;
        for (const int want : {4, 1, 3, 3, 4, 0, 1, 3, 1, 2, 2, 3}) {
            CHECK(fives.below(5) == want);
        }
        demoscene::retro_random unit;
        CHECK(unit.unit() == doctest::Approx(1804289383.0 / 2147483647.0).epsilon(1e-6));
#ifdef __GLIBC__
        demoscene::retro_random ours;
        std::srand(1);
        bool same = true;
        for (int i = 0; i < 100000 && same; ++i) {
            same = ours.rand() == std::rand();
        }
        CHECK(same);
#endif
    }
}
