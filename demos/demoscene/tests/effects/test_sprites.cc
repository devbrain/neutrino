//
// Card 31, 100 Additive Transparent Sprites: the programs Space cycles, and the sprites' frames
// against their programs'.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::sprites") {
    TEST_CASE("Space cycles SPRITES2, SPRITES, SPRITES1, SPRITES3 and bobs, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(31, {"The gallery's own SPRITES2:", "SPRITES:", "SPRITES1:", "SPRITES3:", "bobs:"})
              == variants_shown{.formulas = 5, .files = 5});
    }

    TEST_CASE("SPRITES, SPRITES1, SPRITES3 and bobs draw what their programs drew; R starts bobs again") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(31, 1);  // SPRITES
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xe4cd8592}, {300, 0x00969b51}, {592, 0x8a25efe5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(31, 2);  // SPRITES1
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x97264371}, {300, 0x5dc83b51}, {599, 0x6b391df3}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(31, 3);  // SPRITES3
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x57322246}, {300, 0x3a61ed0a}, {599, 0x67088211}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(31, 4);  // bobs
            check_frames(run, *effect, 70, {320, 200}, {{1200, neutrino::key::r}},
                         {{600, 0x909deb66}, {1300, 0x05b2a007}, {1399, 0x3eeb191c}});
        }
    }
}
