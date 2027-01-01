//
// Card 44, 3D Waving Cloth & Dot Flag: the programs Space cycles, and dotflag.cpp's frames against
// its program's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::dot_flag") {
    TEST_CASE("Space cycles the gallery's own, dotflag.cpp and EFFECT, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(44, {"The gallery's own:", "dotflag.cpp:", "EFFECT:"})
              == variants_shown{.formulas = 3, .files = 3});
    }

    TEST_CASE("dotflag.cpp draws what its program drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(44, 1);  // dotflag.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x124e1141}, {200, 0xa50cf16f}, {399, 0x238f7ec3}});
        }
    }
}
