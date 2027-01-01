//
// Card 52, Chaos Zoom: the programs Space cycles, chaoszm and the gallery's feedback zoom, and
// chaoszm's frames against its program's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::chaos_zoom") {
    TEST_CASE("Space cycles chaoszm and the feedback zoom, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(52, {"chaoszm:", "The gallery's own feedback zoom:"})
              == variants_shown{.formulas = 2, .files = 2});
    }

    TEST_CASE("the chaos zoom draws what chaoszm drew; P swaps the palette") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(52, 0);
        check_frames(run, *effect, 70, {320, 200}, {{300, neutrino::key::p}},
                     {{70, 0xd94eda3f}, {140, 0xe992d6e2}, {299, 0x54530c46}, {350, 0x15a5cfd3}});
    }
}
