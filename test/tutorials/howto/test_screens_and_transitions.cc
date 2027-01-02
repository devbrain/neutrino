//
// How-to > Screens and transitions: its recipes run headless in their launcher (recipes.hh).
//
#include <doctest/doctest.h>

#include <recipes.hh>

TEST_SUITE("howto::screens_and_transitions") {
    TEST_CASE("the recipes are cards 61 to 68; each opens, runs and goes back on Escape") {
        howto_test::check_recipes({61, 62, 63, 64, 65, 66, 67, 68});
    }

    TEST_CASE("the page's pictures" * doctest::skip()) {
        SUBCASE("pause: the game frozen under the veil, the ball at the top of a bounce") {
            howto_test::recipe_run run({"61"});
            run.frames(208);
            run.press(SDL_SCANCODE_P);
            run.frames(20);                     // the veil has faded in
            run.shot("pause");
        }
        SUBCASE("busy: the spinner over the game, which moves on") {
            howto_test::recipe_run run({"62"});
            run.frames(100);
            run.press(SDL_SCANCODE_S);
            run.frames(40);
            run.shot("busy");
        }
        SUBCASE("fades: the level a quarter of a second into its fade from white") {
            howto_test::recipe_run run({"63"});
            run.frames(15);
            run.shot("fades");
        }
        SUBCASE("iris: the iris closing on the hero over LEVEL 1") {
            howto_test::recipe_run run({"64"});
            run.frames(10);
            run.press(SDL_SCANCODE_I);
            run.frames(19);
            run.shot("iris");
        }
        SUBCASE("iris_out: LEVEL 1 shrinking away in a circle over LEVEL 2") {
            howto_test::recipe_run run({"64"});
            run.frames(10);
            run.press(SDL_SCANCODE_O);
            run.frames(23);
            run.shot("iris_out");
        }
        SUBCASE("level_intro: the letters of LEVEL in flight") {
            howto_test::recipe_run run({"65"});
            run.frames(28);
            run.shot("level_intro");
        }
        SUBCASE("low_res: the low-resolution world under the HUD") {
            howto_test::recipe_run run({"66"});
            run.frames(52);
            run.shot("low_res");
        }
        SUBCASE("split_screen: the two views, each on its player") {
            howto_test::recipe_run run({"67"});
            run.frames(10);
            run.shot("split_screen");
        }
        SUBCASE("thumbnail: the save menu, slot 1 holding the game's picture") {
            howto_test::recipe_run run({"68"});
            run.frames(120);
            run.press(SDL_SCANCODE_F5);
            run.frames(10);
            run.shot("thumbnail");
        }
    }
}
