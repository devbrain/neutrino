//
// Card 1, Second Reality Wormhole: the programs Space cycles, and WORMHOL1's and wormhole.cpp's
// frames against their programs'.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::wormhole") {
    TEST_CASE("Space cycles WORMHOLE, WORMHOL1 and wormhole.cpp, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(1, {"The gallery's own WORMHOLE:", "WORMHOL1:", "wormhole.cpp:"})
              == variants_shown{.formulas = 3, .files = 3});
    }

    TEST_CASE("WORMHOL1 and wormhole.cpp draw what their programs drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(1, 1);  // WORMHOL1
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xafefecef}, {100, 0xe466bdb5}, {199, 0xe22fc380}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(1, 2);  // wormhole.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x01729ec9}, {300, 0x1ab4a694}, {599, 0x02a56d76}});
        }
    }
}
