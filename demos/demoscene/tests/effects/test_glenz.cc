//
// Card 41, 3D Glenz Vector Polyhedron: the programs Space cycles, and the glenz cubes' frames
// against their programs'.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::glenz") {
    TEST_CASE("Space cycles the gallery's own, glenzcube.cpp and glenzshadedcube.cpp, each with its texts") {
        launcher_run run({});
        CHECK(check_variants(41, {"The gallery's own:", "glenzcube.cpp:", "glenzshadedcube.cpp:"})
              == variants_shown{.formulas = 3, .files = 3});
    }

    TEST_CASE("glenzcube.cpp and glenzshadedcube.cpp draw what their programs drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(41, 1);  // glenzcube.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0xae4c86dd}, {200, 0x32b64805}, {399, 0x41d3bbc5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(41, 2);  // glenzshadedcube.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x4af18681}, {300, 0x16c18917}, {599, 0xda9077c2}});
        }
    }
}
