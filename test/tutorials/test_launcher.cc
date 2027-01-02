//
// The tutorials' launcher, run headless through its real SDL lifecycle: every tutorial opens,
// runs, and goes back to the cards on Escape.
//
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <drawing_launcher.hh>
#include <launcher.hh>
#include <launcher_run.hh>

namespace {
    using launcher_run = tutorials_test::launcher_run <tutorials::drawing_launcher>;

    /// P, then Escape twice, in whatever part is open: true when that went back to the cards, as
    /// from a part where P pauses (11, 12); false when it quit, as from one where P does nothing.
    [[nodiscard]] bool paused_with_p(launcher_run& run) {
        run.frames(20);
        run.press(SDL_SCANCODE_P);
        run.frames(5);
        run.press(SDL_SCANCODE_ESCAPE);
        run.frames(5);
        run.press(SDL_SCANCODE_ESCAPE);
        run.frames(5);
        return run.running();
    }
}

TEST_SUITE("tutorials::launcher") {
    TEST_CASE("every tutorial's card is registered, in the order of the parts") {
        std::vector <int> parts;
        for (const tutorials::tutorial* t : tutorials::all()) {
            parts.push_back(t->part);
        }
        CHECK(parts == std::vector <int>{1, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16});
    }

    TEST_CASE("each tutorial opens from the command line and runs; Escape goes back to the cards") {
        for (const tutorials::tutorial* t : tutorials::all()) {
            CAPTURE(t->part);
            launcher_run run({std::to_string(t->part)});
            run.frames(60);
            REQUIRE(run.running());
            run.press(SDL_SCANCODE_ESCAPE);     // the tutorial pops itself: the cards
            run.frames(5);
            REQUIRE(run.running());
            run.press(SDL_SCANCODE_ESCAPE);     // the cards pop themselves: the stack is empty
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }

    TEST_CASE("the cards: Enter opens the focused card, the arrows move the focus, Escape quits") {
        launcher_run run({});
        run.frames(5);
        run.press(SDL_SCANCODE_RETURN);         // the first card has the focus: part 1
        run.frames(30);
        REQUIRE(run.running());
        run.press(SDL_SCANCODE_ESCAPE);         // back to the cards
        run.frames(5);
        REQUIRE(run.running());
        // The cards, four to a row: 1 4 5 6 / 7 8 9 10 / 11 12 13 14 / 15 16. Left and Right
        // step along that order, from one row's end to the next row's start. Down: part 7; Left:
        // part 6; Right: part 7; Up: part 1; Down three times: parts 7, 11, 15; Left three times:
        // parts 14, 13, 12. Part 12 pauses with P. Had any one arrow been lost, the focus would
        // end on part 8 or 13, where P does not pause.
        for (const SDL_Scancode arrow : {SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP,
                                         SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN,
                                         SDL_SCANCODE_LEFT, SDL_SCANCODE_LEFT, SDL_SCANCODE_LEFT}) {
            run.press(arrow);
        }
        run.press(SDL_SCANCODE_RETURN);
        REQUIRE(paused_with_p(run));           // part 12 was open: back to the cards
        run.press(SDL_SCANCODE_ESCAPE);         // quits
        run.frames(2);
        CHECK_FALSE(run.running());
    }

    // The cards' rows are 90 units high, 98 apart, from y 44; the group shows y 40 to 332. The
    // fourth row (parts 15 and 16) is below it until the cards scroll.
    TEST_CASE("the cards scroll: End shows the last row, below the first screen, where a click opens a card") {
        SUBCASE("End scrolls to the last card: a click on its row's first card opens part 15") {
            launcher_run run({});
            run.frames(5);
            run.press(SDL_SCANCODE_END);
            run.frames(5);
            run.click(90, 290);                 // unscrolled, part 11 is there
            run.frames(20);
            run.press(SDL_SCANCODE_P);          // P does nothing in part 15
            run.frames(5);
            run.press(SDL_SCANCODE_ESCAPE);     // a part was open: back to the cards
            run.frames(5);
            REQUIRE(run.running());
            run.press(SDL_SCANCODE_ESCAPE);     // the cards quit
            run.frames(5);
            CHECK_FALSE(run.running());
        }
        SUBCASE("unscrolled, the same click opens part 11") {
            launcher_run run({});
            run.frames(5);
            run.click(90, 290);
            CHECK(paused_with_p(run));
        }
        SUBCASE("Home scrolls back: the same click opens part 11 again") {
            launcher_run run({});
            run.frames(5);
            run.press(SDL_SCANCODE_END);
            run.frames(5);
            run.press(SDL_SCANCODE_HOME);
            run.frames(5);
            run.click(90, 290);                 // still scrolled, part 15 is there
            CHECK(paused_with_p(run));
        }
    }

    TEST_CASE("Down from the row above the shorter last row goes to the last card") {
        launcher_run run({});
        run.frames(5);
        // Right three times, Down twice: part 14, the third row's fourth card. Down again: the
        // last row has two cards, so part 16, the last. Left: part 15; Up: part 11, which
        // pauses with P. Had Down stayed on part 14, Left and Up would end on part 9; had it
        // gone to part 15, on part 10: neither pauses.
        for (const SDL_Scancode arrow : {SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT,
                                         SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN,
                                         SDL_SCANCODE_LEFT, SDL_SCANCODE_UP}) {
            run.press(arrow);
        }
        run.press(SDL_SCANCODE_RETURN);
        CHECK(paused_with_p(run));
    }

    TEST_CASE("part 11, a pause overlay: Escape resumes, and a second Escape goes back to the cards") {
        launcher_run run({"11"});
        run.frames(20);
        run.press(SDL_SCANCODE_P);
        run.frames(10);
        run.press(SDL_SCANCODE_ESCAPE);         // the overlay pops itself: the lake
        run.frames(5);
        run.press(SDL_SCANCODE_ESCAPE);         // the lake pops itself: the cards
        run.frames(5);
        REQUIRE(run.running());
        run.press(SDL_SCANCODE_ESCAPE);
        run.frames(2);
        CHECK_FALSE(run.running());
    }

    TEST_CASE("arguments that name no part show the cards") {
        for (const std::vector <std::string>& arguments :
             {std::vector <std::string>{"99"}, std::vector <std::string>{"six"}, std::vector <std::string>{"6", "7"}}) {
            CAPTURE(arguments.front());
            launcher_run run(arguments);
            run.frames(5);
            REQUIRE(run.running());
            run.press(SDL_SCANCODE_ESCAPE);     // the cards were on top: the stack is empty
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }
}
