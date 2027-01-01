//
// Card 18, Electric Field Lines: its frames in each mode and theme, its reset, and its first picture.
//
#include <doctest/doctest.h>

#include <memory>
#include <optional>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::field_lines") {
    TEST_CASE("the charges' heatmap, the grid and the lines alone on M, the second theme on C, drawn as pinned") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(18);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 60, {320, 200},
                     {{120, neutrino::key::m}, {240, neutrino::key::m}, {360, neutrino::key::m},
                      {420, neutrino::key::c}},
                     {{0, 0x366e3b35}, {60, 0x254c356f}, {119, 0xec925001}, {180, 0x01a3f905},
                      {300, 0x68abd898}, {400, 0x989607d5}, {480, 0x8965c2e2}, {599, 0xfab89a51}});
    }

    TEST_CASE("R starts it again: its mode, theme and charges as a new one's") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> fresh = make_card(18);
        const std::unique_ptr <demoscene::effect_base> reset = make_card(18);
        REQUIRE(fresh != nullptr);
        REQUIRE(reset != nullptr);
        for (int frame = 0; frame < 90; ++frame) {
            const std::optional <neutrino::key> k = frame == 20 ? std::optional(neutrino::key::m)
                                                    : frame == 40 ? std::optional(neutrino::key::c)
                                                    : std::nullopt;
            step_frame(*reset, 60, frame, k);
        }
        step(*reset, 1.0f / 60, neutrino::key::r);
        step(*reset, 1.0f / 60);
        step(*fresh, 1.0f / 60);
        CHECK(fnv1a(drawn(run, *reset, {320, 200})) == fnv1a(drawn(run, *fresh, {320, 200})));
    }

    TEST_CASE("drawn before its first update, the charges are already on their paths") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> unstepped = make_card(18);
        const std::unique_ptr <demoscene::effect_base> stepped = make_card(18);
        REQUIRE(unstepped != nullptr);
        REQUIRE(stepped != nullptr);
        step(*stepped, 0.0f);                   // placed by step() at the paths' start
        CHECK(fnv1a(drawn(run, *unstepped, {320, 200})) == fnv1a(drawn(run, *stepped, {320, 200})));
    }
}
