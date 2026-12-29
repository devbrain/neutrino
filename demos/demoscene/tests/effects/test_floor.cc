//
// Card 55, Mode-7 Floor: its frames against floor's.
//
#include <doctest/doctest.h>

#include <memory>

#include <effects/effect_base.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::floor") {
    // The hashes are of floor's frames, built from Turpeau's source on a fixed clock.
    // From frame 610 a row's texture steps add up past an int's range, and wrap as on x86.
    TEST_CASE("the floor turns and bobs under its fog as floor drew it") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(55);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, {},
                     {{100, 0x18d5a8d7}, {300, 0x8c9120b6}, {599, 0xe5b4092e}, {610, 0x552a0cd5}, {700, 0x2e8a98f1},
                      {899, 0x08ecbc6a}});
    }
}
