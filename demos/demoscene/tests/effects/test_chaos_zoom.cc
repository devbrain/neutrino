//
// Card 52, Chaos Zoom: its frames against chaoszm's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::chaos_zoom") {
    TEST_CASE("the chaos zoom draws what chaoszm drew; Space swaps the palette") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(52);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, {{300, neutrino::key::space}},
                     {{70, 0xd94eda3f}, {140, 0xe992d6e2}, {299, 0x54530c46}, {350, 0x15a5cfd3}});
    }
}
