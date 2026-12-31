//
// The gallery's launcher, run headless through its real SDL lifecycle: every effect opens, runs,
// and goes back to the cards on Escape; Tab and Backspace step between effects; the cards take keys
// and clicks; every card's text has glyphs in the fonts that draw it.
//
#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <set>
#include <string>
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
    TEST_CASE("every effect's card is registered, numbered 1 to 64 in order") {
        std::vector <int> numbers;
        for (const demoscene::effect_info* e : demoscene::all()) {
            numbers.push_back(e->number);
        }
        std::vector <int> expected;
        for (int n = 1; n <= 64; ++n) {
            expected.push_back(n);
        }
        CHECK(numbers == expected);
    }

    TEST_CASE("every card's text has glyphs: the cards' in the BIOS font, the HUD's in its font") {
        launcher_run run({});                   // fonts and effects need the application
        const neutrino::font cards = neutrino::font::create(neutrino::bios_font::cga_8x8);
        const neutrino::font hud = demoscene::make_hud_font();
        for (const demoscene::effect_info* e : demoscene::all()) {
            CAPTURE(e->number);
            // The card: its number and program, its name, its description
            check_glyphs(cards, "EFFECT 0123456789 \u00B7 ");
            for (const std::string_view text : {e->original_file, e->name, e->description}) {
                check_glyphs(cards, text);
            }
            for (const std::string_view text : {e->name, e->original_file, e->author, e->math_formula,
                                                e->description, e->controls_hint}) {
                check_glyphs(hud, text);
            }
        }
        // The attractors' own text, which changes with the attractor shown: Space shows the next
        std::set <std::string> formulas;
        const std::unique_ptr <demoscene::effect_base> attractors = make_card(28);
        REQUIRE(attractors != nullptr);
        for (int i = 0; i < 4; ++i) {
            check_glyphs(hud, attractors->math_formula());
            check_glyphs(hud, attractors->description());
            formulas.emplace(attractors->math_formula());
            step(*attractors, 1.0f / 60.0f, neutrino::key::space);
        }
        CHECK(formulas.size() == 4);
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
        CHECK(run.shown() == 64);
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

    // The cards' rows are 150 units high, 158 apart, from y 44; the group shows y 40 to 372.
    TEST_CASE("a click opens the card it hits; End scrolls to the last row") {
        SUBCASE("unscrolled: the first row's middle card, then the second row's first") {
            launcher_run run({});
            run.frames(5);
            run.click(320, 100);
            run.frames(2);                  // the click lands on the release; the gallery opens next
            CHECK(run.shown() == 2);
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            run.click(100, 300);
            run.frames(2);                  // the click lands on the release; the gallery opens next
            CHECK(run.shown() == 4);
        }
        SUBCASE("End: the same click hits the last row's first card") {
            launcher_run run({});
            run.frames(5);
            run.press(SDL_SCANCODE_END);
            run.frames(5);
            run.click(100, 300);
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
