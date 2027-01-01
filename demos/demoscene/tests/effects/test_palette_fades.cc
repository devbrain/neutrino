//
// Card 53, Palette Fades: the programs Space cycles, and the fades' frames against their programs'.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::palette_fades") {
    // The hashes are of the programs' frames in a reference run: Bas's built with BP7 and his
    // units, run in an emulated PC; Gardhage's built from his source on a fixed clock.
    TEST_CASE("Space cycles PALTEST, XFADE, COPPER7 and Gardhage's fade, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(53, {"PALTEST:", "XFADE:", "COPPER7:", "fade:"})
              == variants_shown{.formulas = 4, .files = 4});
    }

    TEST_CASE("PALTEST fades BOTS.PCX up, to a blue scale, cycles it until Enter, to white, back and down") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(53);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, {{1000, neutrino::key::return_key}},
                     {{64, 0x3678538c}, {160, 0x382832c4}, {600, 0xd2821b06}, {1000, 0xba69fd87},
                      {1100, 0x644773c5}, {1220, 0x7587ad05}, {1317, 0xf5caf5c5}});
    }

    TEST_CASE("XFADE cross-fades its credits, the shared pixels holding their colour") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(53);
        REQUIRE(effect != nullptr);
        step(*effect, 0.0f, neutrino::key::space);
        check_frames(run, *effect, 70, {320, 200}, {},
                     {{70, 0xbe1a14f3}, {500, 0x95dd2442}, {1000, 0x3b2ba1de}, {1999, 0x11154927}});
    }

    TEST_CASE("COPPER7's text rows fade in by the colour each row's scanlines take") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(53);
        REQUIRE(effect != nullptr);
        step(*effect, 0.0f, neutrino::key::space);
        step(*effect, 0.0f, neutrino::key::space);
        // from frame 100 on, the port's own: the reference run drew the BIOS font's glyphs the
        // engine had then, of which some were not IBM's; the port reads them as the program did
        check_frames(run, *effect, 70, {640, 400}, {},
                     {{10, 0x219005c1}, {100, 0xb8db7ace}, {300, 0xfebb7516}, {480, 0x96c4f5b6}});
    }

    TEST_CASE("Gardhage's fade brings BOTS.PCX in from black and out again") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(53);
        REQUIRE(effect != nullptr);
        for (int i = 0; i < 3; ++i) {
            step(*effect, 0.0f, neutrino::key::space);
        }
        check_frames(run, *effect, 60, {320, 240}, {},
                     {{100, 0x8a83a0b1}, {300, 0xb4e12917}, {700, 0x53397999}, {1499, 0x53965196}});
    }
}
