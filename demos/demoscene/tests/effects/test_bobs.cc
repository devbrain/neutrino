//
// Card 4, Translucent Shaded Bobs: the programs Space cycles, and dottorus2.cpp's frames against
// its program's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::bobs") {
    TEST_CASE("Space cycles the gallery's own and dottorus2.cpp, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(4, {"The gallery's own", "dottorus2.cpp:"}) == variants_shown{.formulas = 2, .files = 2});
    }

    TEST_CASE("dottorus2.cpp draws what its program drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(4, 1);  // dottorus2.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x1f5383d7}, {300, 0xfb8e222a}, {599, 0x696a6598}});
        }
    }
}
