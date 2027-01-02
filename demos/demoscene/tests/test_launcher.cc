//
// The gallery's launcher, run headless through its real SDL lifecycle: every effect opens, runs,
// and goes back to the cards on Escape; Tab and Backspace step between effects; the cards take keys
// and clicks; every card's text has glyphs in the fonts that draw it and fits its card; every
// effect names its source file, which the status bar shows while the pointer is near the top.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <SDL3/SDL.h>
#include <gallery/effects.hh>
#include <gallery/effect_base.hh>
#include <gallery/gallery_scene.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/text/font.hh>

#include "harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::launcher") {
    TEST_CASE("every effect's card is registered, numbered 1 to 65 in order") {
        std::vector <int> numbers;
        for (const demoscene::effect_info* e : demoscene::all()) {
            numbers.push_back(e->number);
        }
        std::vector <int> expected;
        for (int n = 1; n <= 65; ++n) {
            expected.push_back(n);
        }
        CHECK(numbers == expected);
    }

    TEST_CASE("every card's text has glyphs: the cards' in the BIOS font, the HUD's keys in its font") {
        launcher_run run({});                   // fonts need the application
        const neutrino::font cards = neutrino::font::create(neutrino::bios_font::cga_8x8);
        const neutrino::font hud = demoscene::make_hud_font();
        check_glyphs(cards, "EFFECT 0123456789");
        for (const demoscene::effect_info* e : demoscene::all()) {
            CAPTURE(e->number);
            check_glyphs(cards, e->name);
            check_glyphs(cards, e->summary);
            check_glyphs(hud, e->controls_hint);
        }
    }

    TEST_CASE("every card's name and summary take two lines of it at most") {
        // A card's inside holds 21 of the BIOS font's 8-pixel glyphs across, at least; a line
        // breaks between words.
        constexpr std::size_t across = 21;
        const auto lines = [](std::string_view text) {
            std::size_t count = 1;
            std::size_t line = 0;
            for (std::size_t at = 0; at < text.size();) {
                const std::size_t end = std::min(text.find(' ', at), text.size());
                const std::size_t word = end - at;
                if (line > 0 && line + 1 + word > across) {
                    ++count;
                    line = 0;
                }
                line += (line > 0 ? 1 : 0) + word;
                at = end + 1;
            }
            return count;
        };
        for (const demoscene::effect_info* e : demoscene::all()) {
            CAPTURE(e->number);
            CHECK_FALSE(e->summary.empty());
            CHECK(lines(e->name) <= 2);
            CHECK(lines(e->summary) <= 2);
        }
        CHECK(lines("Rings and dots flying down a wormhole") == 2);
        CHECK(lines("A checkerboard rippling in 3D and more") == 3);
    }

    TEST_CASE("every card's first program names a source file of its own") {
        launcher_run run({});                   // the effects need the application
        const neutrino::font hud = demoscene::make_hud_font();
        std::set <std::string> files;
        for (const demoscene::effect_info* e : demoscene::all()) {
            CAPTURE(e->number);
            const std::unique_ptr <demoscene::effect_base> effect = e->make_effect();
            REQUIRE(effect != nullptr);
            check_source_file(effect->source_file(), hud);
            files.emplace(effect->source_file());
        }
        CHECK(files.size() == demoscene::all().size());
    }

    TEST_CASE("in an effect, the status bar shows while the pointer is near the top, and not otherwise") {
        launcher_run run({"62"});
        run.frames(5);
        REQUIRE(run.shown() == 62);
        // The bar's left edge, drawn opaque, 10 pixels in and from 8 down
        const auto bar_shown = [] {
            const neutrino::image rgb = window_image();
            return same_rgb(pixel_at(rgb, 10 * rgb.width() / 640, 12 * rgb.height() / 400),
                            neutrino::color{60, 90, 140, 255});
        };
        CHECK_FALSE(bar_shown());
        run.point_at(320, 10);
        run.frames(1);
        CHECK(bar_shown());
        run.point_at(320, 39);
        run.frames(1);
        CHECK(bar_shown());
        run.point_at(320, 41);
        run.frames(1);
        CHECK_FALSE(bar_shown());
        run.point_at(320, 5);
        run.press(SDL_SCANCODE_F1);             // the HUD hides; the bar is the pointer's
        CHECK(bar_shown());
    }

    TEST_CASE("each effect opens from the command line and runs; Escape goes back to the cards") {
        for (const demoscene::effect_info* e : demoscene::all()) {
            CAPTURE(e->number);
            launcher_run run({std::to_string(e->number)});
            run.frames(20);
            REQUIRE(run.running());
            CHECK(run.shown() == e->number);
            run.press(SDL_SCANCODE_ESCAPE);     // the gallery pops itself: the cards
            run.frames(3);
            REQUIRE(run.running());
            CHECK(run.shown() == std::nullopt);
            run.press(SDL_SCANCODE_ESCAPE);     // the cards pop themselves: the stack is empty
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }

    TEST_CASE("in an effect, Tab and Page Down show the next, Backspace and Page Up the one before, around the ends") {
        launcher_run run({"1"});
        run.frames(5);
        REQUIRE(run.shown() == 1);
        run.press(SDL_SCANCODE_BACKSPACE);
        CHECK(run.shown() == 65);
        run.press(SDL_SCANCODE_TAB);
        CHECK(run.shown() == 1);
        run.press(SDL_SCANCODE_TAB);
        CHECK(run.shown() == 2);
        run.press(SDL_SCANCODE_PAGEDOWN);
        CHECK(run.shown() == 3);
        run.press(SDL_SCANCODE_PAGEUP);
        CHECK(run.shown() == 2);
        run.press(SDL_SCANCODE_F1);             // the HUD hides; the effect stays
        run.frames(5);
        CHECK(run.shown() == 2);
    }

    TEST_CASE("the cards: Enter opens the focused card, the arrows move the focus, three to a row") {
        launcher_run run({});
        run.frames(5);
        CHECK(run.shown() == std::nullopt);
        run.press(SDL_SCANCODE_RETURN);         // the first card has the focus
        CHECK(run.shown() == 1);
        run.press(SDL_SCANCODE_ESCAPE);
        run.frames(3);
        // Down: effect 4; Right: 5; Up: 2; Left: 1; Down twice: 4, 7; Right: 8.
        for (const SDL_Scancode arrow : {SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_LEFT,
                                         SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT}) {
            run.press(arrow);
        }
        run.press(SDL_SCANCODE_RETURN);
        CHECK(run.shown() == 8);
        run.press(SDL_SCANCODE_ESCAPE);
        run.frames(3);
        run.press(SDL_SCANCODE_ESCAPE);         // quits
        run.frames(2);
        CHECK_FALSE(run.running());
    }

    TEST_CASE("Escape from an effect focuses the card of the effect shown last") {
        SUBCASE("after Tab: Enter opens the effect Tab showed") {
            launcher_run run({});
            run.frames(5);
            run.press(SDL_SCANCODE_RETURN);     // effect 1
            run.press(SDL_SCANCODE_TAB);
            run.press(SDL_SCANCODE_TAB);
            run.press(SDL_SCANCODE_TAB);        // effect 4
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            REQUIRE(run.shown() == std::nullopt);
            run.press(SDL_SCANCODE_RETURN);
            CHECK(run.shown() == 4);
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            run.press(SDL_SCANCODE_RIGHT);      // from effect 4's card: effect 5
            run.press(SDL_SCANCODE_RETURN);
            CHECK(run.shown() == 5);
        }
        SUBCASE("opened from the command line: its card has the focus on the way back") {
            launcher_run run({"30"});
            run.frames(5);
            run.press(SDL_SCANCODE_BACKSPACE);  // effect 29
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            run.press(SDL_SCANCODE_RETURN);
            CHECK(run.shown() == 29);
        }
    }

    // The cards' rows are 72 units high, 80 apart, from y 44; the group shows y 40 to 372.
    TEST_CASE("a click opens the card it hits; End scrolls to the last row") {
        SUBCASE("unscrolled: the first row's middle card, then the second row's first") {
            launcher_run run({});
            run.frames(5);
            run.click(320, 100);
            run.frames(2);                  // the click lands on the release; the gallery opens next
            CHECK(run.shown() == 2);
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            run.click(100, 160);
            run.frames(2);                  // the click lands on the release; the gallery opens next
            CHECK(run.shown() == 4);
        }
        SUBCASE("End: a click on the group's bottom row hits the last row's first card") {
            launcher_run run({});
            run.frames(5);
            run.press(SDL_SCANCODE_END);
            run.frames(5);
            run.click(100, 330);
            run.frames(2);                  // the click lands on the release; the gallery opens next
            const auto cards = static_cast <int>(demoscene::all().size());
            CHECK(run.shown() == (cards - 1) / 3 * 3 + 1);  // three cards a row
        }
    }

    TEST_CASE("arguments that name no effect show the cards") {
        for (const std::vector <std::string>& arguments :
             {std::vector <std::string>{"99"}, std::vector <std::string>{"plasma"},
              std::vector <std::string>{"5", "6"}}) {
            CAPTURE(arguments.front());
            launcher_run run(arguments);
            run.frames(5);
            REQUIRE(run.running());
            CHECK(run.shown() == std::nullopt);
            run.press(SDL_SCANCODE_ESCAPE);     // the cards were on top: the stack is empty
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }
}
