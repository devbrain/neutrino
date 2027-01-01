//
// Card 35, Kaleidoscope Line Dance: the programs Space cycles, linedance3.cpp's chain and the
// gallery's Qix.
//
#include <doctest/doctest.h>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::line_dance") {
    TEST_CASE("Space cycles linedance3.cpp and Qix, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(35, {"linedance3.cpp:", "The gallery's own Qix:"})
              == variants_shown{.formulas = 2, .files = 2});
    }
}
