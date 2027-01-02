//
// How-to > HUD and text: its recipes run headless in their launcher (recipes.hh).
//
#include <doctest/doctest.h>

#include <recipes.hh>

#include <string>

namespace {
    // Recipe @p number run for @p frames frames (60 are about a second), then its picture @p name.
    void picture(int number, int frames, const std::string& name) {
        howto_test::recipe_run run({std::to_string(number)});
        run.frames(frames);
        run.shot(name);
    }
}

TEST_SUITE("howto::hud_and_text") {
    TEST_CASE("the recipes are cards 11 to 17; each opens, runs and goes back on Escape") {
        howto_test::check_recipes({11, 12, 13, 14, 15, 16, 17});
    }

    // The page's pictures, in website/static/img/howto/hud-and-text/ (recipes.hh says how to
    // take them). Every recipe is driven by its own timers: each picture is a moment of its run.
    TEST_CASE("the page's pictures" * doctest::skip()) {
        // Just after the boss's third hit, its bar still pale; the gun reloading its third round.
        picture(11, 170, "health-bar");
        // Q ready and glowing, the others charging, R a third of the way.
        picture(12, 117, "cooldown");
        // Five scores of 250: the line at the bottom says frames 200, HUD drawn 6 times.
        picture(13, 199, "score");
        // Three numbers in the air: a fading one, a white one and a critical one.
        picture(14, 156, "floating-numbers");
        // Gloop and Berry off the screen at both sides, their plates pinned to its edges.
        picture(15, 180, "name-plate");
        // GET READY lit, and the count nearly done, the time red.
        picture(16, 165, "blink-and-count");
        picture(17, 60, "text-effects");
    }
}
