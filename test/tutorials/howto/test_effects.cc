//
// How-to > Effects: its recipes run headless in their launcher (recipes.hh).
//
#include <doctest/doctest.h>

#include <recipes.hh>

TEST_SUITE("howto::effects") {
    TEST_CASE("the recipes are cards 51 to 58; each opens, runs and goes back on Escape") {
        howto_test::check_recipes({51, 52, 53, 54, 55, 56, 57, 58});
    }

    // The page's pictures, each recipe brought to the state its picture shows (recipes.hh).
    TEST_CASE("the page's pictures" * doctest::skip()) {
        SUBCASE("shake: two quick hits, the world thrown down and to the left") {
            howto_test::recipe_run run({"51"});
            run.frames(45);
            run.press(SDL_SCANCODE_SPACE);
            run.press(SDL_SCANCODE_SPACE);
            run.frames(1);
            run.shot("shake");
        }
        SUBCASE("flash: the third hit on the boss, a moment after it") {
            howto_test::recipe_run run({"52"});
            run.frames(20);
            run.press(SDL_SCANCODE_SPACE);
            run.frames(30);
            run.press(SDL_SCANCODE_SPACE);
            run.frames(30);
            run.press(SDL_SCANCODE_SPACE);
            run.frames(1);
            run.shot("flash");
        }
        SUBCASE("darkness: full darkness, the torch right of the middle") {
            howto_test::recipe_run run({"53"});
            run.frames(30);
            run.shot("darkness");
        }
        SUBCASE("trail: the ball past its first bounce, climbing to the right") {
            howto_test::recipe_run run({"54"});
            run.frames(123);
            run.shot("trail");
        }
        SUBCASE("sparks: the demo's third burst just thrown, its second spread out") {
            howto_test::recipe_run run({"55"});
            run.frames(150);
            run.shot("sparks");
        }
        SUBCASE("laser: the two beams") {
            howto_test::recipe_run run({"56"});
            run.frames(30);
            run.shot("laser");
        }
        SUBCASE("fire: the fire risen") {
            howto_test::recipe_run run({"57"});
            run.frames(120);
            run.shot("fire");
        }
        SUBCASE("starfield: the stars in flight") {
            howto_test::recipe_run run({"58"});
            run.frames(60);
            run.shot("starfield");
        }
    }
}
