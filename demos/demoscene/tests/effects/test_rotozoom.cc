//
// Card 25, Texture Rotozoomer: the programs Space cycles, and TEXTURE's and LABER's frames
// against their programs'.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::rotozoom") {
    TEST_CASE("Space cycles TEXTURE, LABER and the gallery's own, each with its texts") {
        launcher_run run({});
        CHECK(check_variants(25, {"TEXTURE:", "LABER:", "The gallery's own:"})
              == variants_shown{.formulas = 3, .files = 3});
    }

    TEST_CASE("TEXTURE draws what its program drew, and starts again on Enter") {
        // Its frames repeat after 720; the reference run's matched all of them and 72 more
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(25, 0);
        check_frames(run, *effect, 70, {320, 200}, {{700, neutrino::key::return_key}},
                     {{45, 0x43d9d3ad}, {100, 0x8ac8e404}, {360, 0x29f6c9a9}, {450, 0x55f882e0}, {600, 0x19bd3a9b},
                      {800, 0x8ac8e404}});
    }

    TEST_CASE("LABER draws what its program drew in two planes and in one, 1 and 2 starting it again") {
        // Its frames repeat after 1024 passes; the reference runs' matched over a whole cycle in
        // two planes and 297 passes in one. Frame 800 is frame 100 again, 2 having started it over
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(25, 1);
        check_frames(run, *effect, 70, {320, 200}, {{400, neutrino::key::num_1}, {700, neutrino::key::num_2}},
                     {{0, 0xea010fff}, {100, 0x1440ba98}, {400, 0x6a9ed3e4}, {450, 0xe2387f00}, {700, 0xea010fff},
                      {800, 0x1440ba98}});
    }
}
