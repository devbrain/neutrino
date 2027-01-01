//
// Card 14, Phosphor Lissajous Trails: the programs Space cycles, and the curves' frames against
// their programs', with lissajou's keys.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::lissajous") {
    TEST_CASE("Space cycles FADEPLOT, PLOT, DOTS3, linedance2.cpp and lissajou, each with its texts") {
        launcher_run run({});
        CHECK(check_variants(14, {"The gallery's own phosphor knots:", "PLOT:", "DOTS3:", "linedance2.cpp:",
                                  "lissajou:"})
              == variants_shown{.formulas = 5, .files = 5});
    }

    TEST_CASE("PLOT, DOTS3, linedance2.cpp and lissajou draw what their programs drew; K, A and Enter work lissajou") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(14, 1);  // PLOT
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xf135f18a}, {350, 0x33b77416}, {692, 0xd6e4c54b}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(14, 2);  // DOTS3
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xd60802b9}, {200, 0xfa575e71}, {399, 0x285404f3}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(14, 3);  // linedance2.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x6669d665}, {300, 0x2f983dc5}, {599, 0xc52e7f09}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(14, 4);  // lissajou
            check_frames(run, *effect, 70, {320, 200}, {{300, neutrino::key::k}, {600, neutrino::key::k},
                          {900, neutrino::key::k}, {1200, neutrino::key::k}, {1500, neutrino::key::k},
                          {1800, neutrino::key::k}, {2000, neutrino::key::a}, {2100, neutrino::key::return_key},
                          {2200, neutrino::key::a}, {2300, neutrino::key::k}},
                         {{250, 0x3f3afe0d}, {550, 0x8f231186}, {850, 0x8ff2db92}, {1150, 0x4b13b071},
                          {1450, 0x19d15cbc}, {1750, 0x202e1100}, {2050, 0x020b454a}, {2150, 0x2dffd6f9},
                          {2250, 0x2eee9f7f}, {2399, 0xb3888e66}});
        }
    }
}
