//
// Card 40, Stretch & Wobble Scroller: the programs Space cycles, the copper backdrop's key, and the
// stretchers' pictures against their programs'.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <vector>

#include <SDL3/SDL.h>
#include <gallery/effect_base.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::stretch_scroll") {
    TEST_CASE("Space cycles STRSCR, EFFECT4, its harmonic twin, EFFECT2, STRETCH and SCR_UP, each with its texts") {
        launcher_run run({});
        // STRSCR's harmonic twin is a mode of its program, in its file
        CHECK(check_variants(40, {"STRSCR:", "EFFECT4:", "The gallery's own STRSCR:", "EFFECT2:", "STRETCH:",
                                  "SCR_UP:"}) == variants_shown{.formulas = 6, .files = 5});
    }

    TEST_CASE("B switches the copper backdrop of STRSCR and its harmonic twin; Space comes round to them fresh") {
        launcher_run run({"40"});
        run.frames(5);
        REQUIRE(run.shown() == 40);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        // The status line's text pixels, palette entry 255: which stretcher it names.
        const auto status_line = [] {
            const neutrino::image rgb = window_image();
            std::vector <bool> text;
            for (std::size_t y = rgb.height() * 188 / 200; y < rgb.height(); ++y) {
                for (std::size_t x = 0; x < rgb.width(); ++x) {
                    text.push_back(same_rgb(pixel_at(rgb, x, y), neutrino::color{255, 240, 160, 255}));
                }
            }
            return text;
        };
        // The top left pixel: a copper bar, or black without the backdrop.
        const auto backdrop_shown = [] {
            return !same_rgb(pixel_at(window_image(), 0, 0), neutrino::colors::black);
        };
        // STRSCR, EFFECT4, the harmonic STRSCR, EFFECT2, STRETCH, SCR_UP, and STRSCR again
        const bool copper[] = {true, false, true, false, false, false, true};
        std::vector <std::vector <bool>> status;
        for (int i = 0; i < 7; ++i) {
            CAPTURE(i);
            if (i > 0) {
                run.press(SDL_SCANCODE_SPACE);
            }
            run.frames(3);
            CHECK(run.shown() == 40);
            if (!copper[i]) {
                run.press(SDL_SCANCODE_B);
                run.frames(3);
                CHECK(run.running());
                continue;
            }
            status.push_back(status_line());     // a fresh stretcher's: its name, the default values
            CHECK(backdrop_shown());
            run.press(SDL_SCANCODE_B);
            CHECK_FALSE(backdrop_shown());
            run.press(SDL_SCANCODE_W);
            run.press(SDL_SCANCODE_UP);
            run.press(SDL_SCANCODE_RIGHT);
            run.frames(3);
            CHECK(run.running());
            CHECK(run.shown() == 40);
        }
        REQUIRE(status.size() == 3);
        CHECK(status[0] != status[1]);          // STRSCR, harmonic
        CHECK(status[2] == status[0]);          // around to STRSCR
    }

    // EFFECT2's passes and EFFECT4's steps are the emulated PC's pictures, in their order, where
    // each comes here.
    TEST_CASE("EFFECT4, EFFECT2, STRETCH and SCR_UP draw their programs' pictures") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(40, 1);  // EFFECT4
            check_frames(run, *effect, 70, {320, 200}, {},
                         {{0, 0xa30a6d22}, {92, 0x52a6af84}, {112, 0x4194be8a}, {132, 0xd42c7d14}, {156, 0x55e40280},
                          {192, 0x5b62a0dc}, {196, 0x2051199c}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(40, 3);  // EFFECT2
            check_frames(run, *effect, 70, {320, 200}, {},
                         {{89, 0x71feea2c}, {200, 0x8d65f539}, {400, 0x755a27c3}, {568, 0xf5caf5c5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(40, 4);  // STRETCH
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xa1f641d5}, {250, 0x6deb7ad9}, {492, 0xd11afe4d}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(40, 5);  // SCR_UP
            // from frame 400 on, the port's own: the reference run drew the BIOS font's 'S' the engine
            // had then, not IBM's; the port reads the glyphs as the program did
            check_frames(run, *effect, 70, {256, 256}, {}, {{1, 0x795a70ab}, {400, 0x0a2eabc8}, {799, 0xe97586db}});
        }
    }
}
