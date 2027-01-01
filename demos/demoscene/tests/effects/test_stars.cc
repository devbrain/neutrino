//
// Card 6, 3D Warp Starfield: the programs Space cycles, and the starfields' frames against their
// programs'.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::stars") {
    TEST_CASE("Space cycles STARS, ROT2, 3D_STARS, stars.cpp, stars3.cpp and starfld, each with its texts") {
        launcher_run run({});
        CHECK(check_variants(6, {"The gallery's own STARS:", "ROT2:", "3D_STARS:", "stars.cpp:", "stars3.cpp:",
                                 "starfld:"}) == variants_shown{.formulas = 6, .files = 6});
    }

    TEST_CASE("ROT2, 3D_STARS, stars.cpp, stars3.cpp and starfld draw what their programs drew; T changes starfld's") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(6, 1);  // ROT2
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x0b97abbf}, {450, 0xfe8452b7}, {892, 0x166f2285}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(6, 2);  // 3D_STARS
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xfca718b0}, {300, 0x3aeec467}, {599, 0x663635b3}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(6, 3);  // stars.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x0d329285}, {300, 0xf20abdd5}, {599, 0x0c7923e5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(6, 4);  // stars3.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0xbe6d786d}, {300, 0x582a5c15}, {599, 0x7ca348a5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(6, 5);  // starfld
            check_frames(run, *effect, 70, {320, 200}, {{600, neutrino::key::t}, {1200, neutrino::key::t},
                          {1800, neutrino::key::t}},
                         {{300, 0xa5240933}, {900, 0xf7c1178f}, {1500, 0x6bde08f7}, {1999, 0x2c5572fb}});
        }
    }
}
