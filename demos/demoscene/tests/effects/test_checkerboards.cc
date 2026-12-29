//
// Card 56, Layered Checkerboards: its frames against checkbrd's.
//
#include <doctest/doctest.h>

#include <memory>

#include <effects/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::checkerboards") {
    // The hashes are of checkbrd's frames, built from Turpeau's source on a fixed clock.
    TEST_CASE("the checkerboards draw what checkbrd drew; Space moves to the next of its three") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(56);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, {{300, neutrino::key::space}, {600, neutrino::key::space}},
                     {{100, 0xe55da1f7}, {299, 0x94c29f70}, {450, 0xc57a6ed7}, {750, 0x173c095e}, {899, 0x459f6e67}});
    }
}
