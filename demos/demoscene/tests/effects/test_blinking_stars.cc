//
// Card 32, Blinking / Twinkling Stars: the programs Space cycles, STARS's frames against its
// program's, and the gallery's own sky mode on M.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>

#include <effects/blinking_stars/blinking_stars.hh>
#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::blinking_stars") {
    TEST_CASE("Space cycles STARS and the gallery's twinkling stars, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(32, {"STARS (1995):", "The gallery's own twinkling stars:"})
              == variants_shown{.formulas = 2, .files = 2});
    }

    // Compared with a reference run of the program, the time of day 12:00:00.00 as it seeded its
    // random numbers, the port matched all 1200 of its frames, a pass every two
    TEST_CASE("STARS lights its stars where and when its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(32, 0);
        check_frames(run, *effect, 70, {320, 200}, {},
                     {{2, 0x47c4d5e5}, {3, 0x47c4d5e5}, {600, 0x98520686}, {1199, 0xbcca42ef}});
    }

    // Enter ends the run and starts the next, seeded from the time of day then; the port matched
    // all 600 frames of a reference run started at that time
    TEST_CASE("Enter starts STARS again, a sky of its own from the time of day") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(32, 0);
        check_frames(run, *effect, 70, {320, 200}, {{400, neutrino::key::return_key}},
                     {{400, 0xf5caf5c5}, {402, 0xd350c17d}, {999, 0x406f6fa8}});
    }

    TEST_CASE("M, not Space, changes the gallery's own sky: Space is the card's") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> plain = make_variant(32, 1);
        const std::unique_ptr <demoscene::effect_base> lined = make_variant(32, 1);
        step(*lined, 0.0f, neutrino::key::m);
        step(*plain, 0.0f);
        // the program itself, as the card does not pass it Space
        const std::unique_ptr <demoscene::effect_base> quiet = demoscene::make_twinkling_constellations();
        const std::unique_ptr <demoscene::effect_base> spaced = demoscene::make_twinkling_constellations();
        step(*spaced, 0.0f, neutrino::key::space);
        step(*quiet, 0.0f);
        for (int i = 0; i < 120; ++i) {
            for (demoscene::effect_base* effect : {plain.get(), lined.get(), quiet.get(), spaced.get()}) {
                step(*effect, 1.0f / 60);
            }
        }
        CHECK(fnv1a(drawn(run, *plain, {320, 200})) != fnv1a(drawn(run, *lined, {320, 200})));
        CHECK(fnv1a(drawn(run, *quiet, {320, 200})) == fnv1a(drawn(run, *spaced, {320, 200})));
    }

    TEST_CASE("the gallery's own sky: S starts a shooting star, its head one pixel of the brightest trail colour") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> sky = demoscene::make_twinkling_constellations();
        step(*sky, 1.0f / 60, neutrino::key::s);
        // entry 220, the trail's brightest, (60, 60, 63) in the DAC's 6 bits; the trail itself has
        // dimmed a step by the time it is drawn
        const neutrino::color brightest = neutrino::from_vga6(60, 60, 63);
        const std::vector <neutrino::color> pixels = drawn(run, *sky, {320, 200});
        CHECK(std::ranges::count_if(pixels, [&](const neutrino::color& c) { return same_rgb(c, brightest); }) == 1);
    }
}
