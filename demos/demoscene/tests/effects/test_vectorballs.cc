//
// Card 21, 3D Vectorballs: the programs Space cycles, VECTBALL and the gallery's own vectorballs,
// and VECTBALL's frames against its program's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::vectorballs") {
    TEST_CASE("Space cycles VECTBALL and the gallery's vectorballs, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(21, {"VECTBALL:", "The gallery's own vectorballs:"})
              == variants_shown{.formulas = 2, .files = 2});
    }

    // Compared with a reference run of the program, its timer's work done at each retrace, the
    // port matched all 4588 of its frames, frame n showing the page pass n + 1 set: the balls
    // leaving the centre at pass 31 and morphing through the forms back to it, the fade to white
    // at pass 2600 and the fade in on the logos, part two's fountain, its count skipping at 300,
    // a ball left out with its left edge at column 304 and one drawn at 303, the heights falling
    // from 900, the turn from 1150 and the radii shrinking from 1750, and the fades at its end. The
    // original then ends; here it starts again, its frames those of its start
    TEST_CASE("VECTBALL morphs its balls, then sends them round in a fountain, as its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(21, 0);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 400}, {},
                     {{0, 0x53b94dc5}, {1, 0x542aff15}, {29, 0x542aff15}, {30, 0x542aff15}, {31, 0xee6616c5},
                      {60, 0x221b89b1}, {400, 0xf1fb829d}, {1000, 0xc388ae79}, {1729, 0x17030d99}, {2479, 0xe8accbcd},
                      {2480, 0xbfff8fdd}, {2598, 0x542aff15}, {2599, 0xcdf6c9c5}, {2600, 0x02fa89c5},
                      {2610, 0xd0f369c5}, {2618, 0xfcd9ae1d}, {2619, 0x00a43b7d}, {2620, 0x00a43b7d},
                      {2621, 0x6371ab5d}, {2919, 0x4b50decd}, {2920, 0x81a2428d}, {2968, 0x096b1595},
                      {3012, 0x198c19d5}, {3520, 0x06e9e595}, {3620, 0x7edfea8d}, {3770, 0x4012692d},
                      {4370, 0x8afee161}, {4500, 0x032e6961}, {4567, 0xf9d6ea41}, {4568, 0xcdf6c9c5},
                      {4569, 0x02fa89c5}, {4580, 0x2544a9c5}, {4587, 0x87cfbdc5}, {4589, 0x53b94dc5},
                      {4590, 0x53b94dc5}, {4591, 0x542aff15}, {4650, 0x221b89b1}});
    }

    // A second reference run pressed Enter at pass 301, which ended part one, and again during the
    // fade, the key waiting for part two's first pass to end it; the port matched all its 340
    // frames
    TEST_CASE("VECTBALL ends each part on a key, one pressed during the fade waiting for part two") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(21, 0);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 400},
                     {{300, neutrino::key::return_key}, {310, neutrino::key::return_key}},
                     {{57, 0xf02d3231}, {299, 0x27e0ad25}, {300, 0xcdf6c9c5}, {301, 0x02fa89c5}, {309, 0xe80f0dc5},
                      {310, 0x44a669c5}, {311, 0xd0f369c5}, {319, 0xfcd9ae1d}, {320, 0x00a43b7d}, {321, 0xcdf6c9c5},
                      {322, 0x02fa89c5}, {330, 0xe80f0dc5}, {339, 0xb5e9bdc5}, {343, 0x53b94dc5}, {344, 0x542aff15},
                      {400, 0xf02d3231}});
    }

    // A third reference run pressed Enter once, at pass 301: the key read as part one ended, part
    // two runs on; the port matched all its 458 frames
    TEST_CASE("VECTBALL reads a key once, part two running on after the key that ended part one") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(21, 0);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 400}, {{300, neutrino::key::return_key}},
                     {{299, 0x27e0ad25}, {300, 0xcdf6c9c5}, {320, 0x00a43b7d}, {321, 0x00a43b7d}, {322, 0x6371ab5d},
                      {360, 0xfdde1cb9}, {400, 0x383a9ec1}, {457, 0xe33584c9}});
    }
}
