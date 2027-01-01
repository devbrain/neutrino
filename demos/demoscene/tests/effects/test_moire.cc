//
// Card 34, Moiré Optical Interference: the programs Space cycles, MODEX's and HICOL2's frames
// against their programs', and the gallery's own moiré's mode key.
//
#include <doctest/doctest.h>

#include <memory>
#include <optional>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::moire") {
    TEST_CASE("Space cycles MODEX, HICOL2 and the gallery's own, each with its texts") {
        launcher_run run({});
        CHECK(check_variants(34, {"MODEX:", "HICOL2:", "The gallery's own:"})
              == variants_shown{.formulas = 3, .files = 3});
    }

    TEST_CASE("MODEX shows what its program showed, its split moving a pass ahead of its start address") {
        // Compared over the reference run's 287 passes after its drawing, the port matched every one
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(34, 0);
            check_frames(run, *effect, 70, {320, 400}, {},
                         {{0, 0x7389d895}, {1, 0x18f2a7ed}, {37, 0x3054ee65}, {99, 0xfea7cad5},
                          {100, 0xab3e4915}, {286, 0xa3e29375}});
        }
        // Enter is read after the turn: the turn runs on to its last pass, then it starts again at
        // the mode's start address, where going on would have started at the last pass's
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(34, 0);
        check_frames(run, *effect, 70, {320, 400}, {{150, neutrino::key::return_key}},
                     {{150, 0x4214df75}, {199, 0xfea7cad5}, {200, 0x7389d895}, {201, 0x18f2a7ed}});
    }

    TEST_CASE("HICOL2 draws what its program drew, its rows on 400 scanlines") {
        // Compared over all of the reference run's 1090 passes, and over passes 6493 to 6692 of a
        // longer one, across pass 6554, where 10·ctr wraps at 16 bits, the port matched every one
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(34, 1);
        check_frames(run, *effect, 70, {320, 400}, {},
                     {{0, 0x676999d5}, {300, 0x5dd614b5}, {700, 0xa6262ddd}, {1089, 0x027e80b5},
                      {6692, 0xd8ae41b5}});
    }

    TEST_CASE("the gallery's own moiré changes its interference mode on M") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> plain = make_variant(34, 2);
        const std::unique_ptr <demoscene::effect_base> again = make_variant(34, 2);
        const std::unique_ptr <demoscene::effect_base> moded = make_variant(34, 2);
        for (int frame = 0; frame < 10; ++frame) {
            step_frame(*plain, 70, frame);
            step_frame(*again, 70, frame);
            step_frame(*moded, 70, frame,
                       frame == 5 ? std::optional <neutrino::key>(neutrino::key::m) : std::nullopt);
        }
        const auto hash = [&](demoscene::effect_base& effect) { return fnv1a(drawn(run, effect, {320, 200})); };
        CHECK(hash(*plain) == hash(*again));
        CHECK(hash(*plain) != hash(*moded));
    }
}
