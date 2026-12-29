//
// Card 48, Text-Mode Scrollers: the scrollers Space cycles and their keys, TheDraw's raster bars,
// and the scrollers' text screens against their programs'.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <set>
#include <string>
#include <string_view>

#include <SDL3/SDL.h>
#include <gallery/effect_base.hh>
#include <gallery/gallery_scene.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/text/font.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::text_mode") {
    TEST_CASE("Space cycles nine scrollers in their programs' order; C switches TheDraw's raster bars, T SCROLL's") {
        launcher_run run({});                   // the screen's canvas needs the application
        const std::unique_ptr <demoscene::effect_base> scrollers = make_card(48);
        REQUIRE(scrollers != nullptr);
        const neutrino::font hud = demoscene::make_hud_font();
        const auto press = [&scrollers](neutrino::key k) {
            step(*scrollers, 1.0f / 60.0f, k);
        };
        std::set <std::string> formulas;
        std::set <std::string> descriptions;
        const auto note = [&](std::string_view program) {
            CHECK(scrollers->description().starts_with(program));
            check_glyphs(hud, scrollers->math_formula());
            check_glyphs(hud, scrollers->description());
            formulas.emplace(scrollers->math_formula());
            descriptions.emplace(scrollers->description());
        };
        const std::string thedraw(scrollers->math_formula());
        note("SCR_TXT2:");
        press(neutrino::key::c);                // raster bars
        note("TXTSCR2:");
        const std::string raster(scrollers->math_formula());
        press(neutrino::key::r);                // a restart keeps them
        CHECK(scrollers->math_formula() == raster);
        press(neutrino::key::space);
        note("SCR_HUGE:");
        press(neutrino::key::space);
        note("SCR_SMTH:");
        press(neutrino::key::space);
        note("SCR_TXT1:");
        press(neutrino::key::space);
        note("SCROLL:");
        press(neutrino::key::t);                // a cell a retrace
        note("SCROLL2:");
        press(neutrino::key::t);
        note("SCROLL:");
        press(neutrino::key::space);
        note("BIGSCROL:");
        press(neutrino::key::space);
        note("CHARTEST:");
        press(neutrino::key::space);
        note("SMTSCR:");
        press(neutrino::key::space);
        note("SCRBUMP:");
        CHECK(formulas.size() == 10);
        CHECK(descriptions.size() == 11);
        press(neutrino::key::space);            // TheDraw made again: no raster bars
        CHECK(scrollers->math_formula() == thedraw);
    }

    TEST_CASE("TheDraw's raster bars replace its light cyan, and stay on through R") {
        launcher_run run({"48"});
        REQUIRE(run.shown() == 48);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        const neutrino::color light_cyan = neutrino::from_vga6(21, 63, 63);
        struct band {
            int light_cyan = 0;                 // pixels of DAC entry 59 as the BIOS sets it
            int raster = 0;                     // pixels of a raster colour: red and blue only
        };
        // The letters' rows 1-5 of 80x50, scanlines 8 to 47, as the window shows them.
        const auto look = [&light_cyan] {
            band b;
            const neutrino::image rgb = window_image();
            for (std::size_t y = rgb.height() * 8 / 400; y < rgb.height() * 48 / 400; ++y) {
                for (std::size_t x = 0; x < rgb.width(); ++x) {
                    const neutrino::color c = pixel_at(rgb, x, y);
                    if (same_rgb(c, light_cyan)) {
                        ++b.light_cyan;
                    } else if (c.g == 0 && (c.r != 0 || c.b != 0)) {
                        ++b.raster;
                    }
                }
            }
            return b;
        };
        // Frames until the letters come in.
        const auto letters = [&] {
            for (int i = 0; i < 600; ++i) {
                run.frames(1);
                const band b = look();
                if (b.light_cyan > 0 || b.raster > 0) {
                    return b;
                }
            }
            FAIL("no letters");
            return band{};
        };
        band b = letters();
        CHECK(b.light_cyan > 0);
        CHECK(b.raster == 0);
        run.press(SDL_SCANCODE_C);
        b = look();
        CHECK(b.light_cyan == 0);
        CHECK(b.raster > 0);
        run.press(SDL_SCANCODE_R);              // a blank band, the letters coming in again
        b = letters();
        CHECK(b.light_cyan == 0);
        CHECK(b.raster > 0);
        run.press(SDL_SCANCODE_C);
        b = look();
        CHECK(b.light_cyan > 0);
        CHECK(b.raster == 0);
    }

    TEST_CASE("Space shows each scroller in turn; C and R work in theirs") {
        launcher_run run({"48"});
        run.frames(10);
        REQUIRE(run.shown() == 48);
        run.press(SDL_SCANCODE_C);              // TheDraw: raster bars on, then off
        run.frames(5);
        run.press(SDL_SCANCODE_C);
        for (int i = 0; i < 5; ++i) {
            run.press(SDL_SCANCODE_SPACE);
            run.frames(i == 0 ? 40 : 10);       // SCR_HUGE: a whole character in
            run.press(SDL_SCANCODE_R);
            run.frames(5);
            CHECK(run.running());
            CHECK(run.shown() == 48);
        }
    }

    // BIGSCROL's, SMTSCR's and SCRBUMP's hashes are the port's own, whose frames were checked
    // against the emulated PC's text screen.
    TEST_CASE("BIGSCROL, SMTSCR and SCRBUMP show what their programs showed on the VGA's text screen") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(48, 5);  // BIGSCROL
            check_frames(run, *effect, 70, {640, 400}, {}, {{1, 0xcb55fdc5}, {120, 0xc9b0afc5}, {249, 0xe45e1bc5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(48, 7);  // SMTSCR
            check_frames(run, *effect, 70, {640, 400}, {}, {{1, 0xab6de95d}, {140, 0x6a193f3d}, {289, 0x84b476fd}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(48, 8);  // SCRBUMP
            check_frames(run, *effect, 70, {640, 400}, {}, {{1, 0x346fe5a6}, {140, 0x5b1c90ce}, {289, 0xc1bc1290}});
        }
    }
}
