//
// Card 17, Bouncing Physics Spheres: the programs Space cycles, and bball's frames against its
// program's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::bounce") {
    TEST_CASE("Space cycles the gallery's own and bball, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(17, {"The gallery's own", "bball:"}) == variants_shown{.formulas = 2, .files = 2});
    }

    TEST_CASE("bball draws what its program drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(17, 1);  // bball
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x442c109e}, {700, 0xc6bb58dc}, {1399, 0x85d40f3a}});
        }
    }
}
