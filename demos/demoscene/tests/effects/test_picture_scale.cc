//
// Card 54, Picture Scale & Mirror: the programs Space cycles, and the scales' frames against their
// programs'.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::picture_scale") {
    TEST_CASE("Space cycles SCALE, EFFECT3 and EFFECT5, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(54, {"SCALE:", "EFFECT3:", "EFFECT5:"}) == variants_shown{.formulas = 3, .files = 3});
    }

    // The hashes are of the programs' pictures in a reference run: Bas's built with BP7 and his
    // units, run in an emulated PC. SCALE's loops that wait for no retrace drew passes as fast as
    // that PC let them, and a pass a retrace here, so from its turns on the frames are the
    // pictures its passes left.
    TEST_CASE("SCALE bounces BOTS.PCX until Enter, turns two copies until Enter, then zooms in") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(54);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, {{300, neutrino::key::return_key}, {600, neutrino::key::return_key}},
                     {{70, 0x1a3726c2}, {200, 0x87b4160a}, {300, 0xe2b61d51}, {450, 0x85298bcd},
                      {599, 0x6ba6eb84}, {650, 0xee02f1bd}, {799, 0x05368046}});
    }

    TEST_CASE("EFFECT3 blows the logo up a pixel size a retrace") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(54);
        REQUIRE(effect != nullptr);
        step(*effect, 0.0f, neutrino::key::space);
        check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x97356030}, {10, 0x312eb0a6}, {19, 0x5baa01aa}});
    }

    TEST_CASE("EFFECT5 scales the logo up from 2x1 pixels, a size a retrace") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(54);
        REQUIRE(effect != nullptr);
        step(*effect, 0.0f, neutrino::key::space);
        step(*effect, 0.0f, neutrino::key::space);
        check_frames(run, *effect, 70, {320, 200}, {}, {{0, 0xfa302a49}, {50, 0x55328157}, {99, 0x76632552}});
    }
}
