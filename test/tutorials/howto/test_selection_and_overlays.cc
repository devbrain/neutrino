//
// How-to > Selection and overlays: its recipes run headless in their launcher (recipes.hh).
//
#include <doctest/doctest.h>

#include <recipes.hh>

TEST_SUITE("howto::selection_and_overlays") {
    TEST_CASE("the recipes are cards 41 to 47; each opens, runs and goes back on Escape") {
        howto_test::check_recipes({41, 42, 43, 44, 45, 46, 47});
    }

    TEST_CASE("the page's pictures" * doctest::skip()) {
        {
            howto_test::recipe_run run({"41"});
            run.frames(10);
            run.move(365, 140);             // over tile 51, 19, forest on the lake's shore
            run.frames(3);
            run.shot("hover");
        }
        {
            howto_test::recipe_run run({"42"});
            run.frames(50);
            run.shot("pulsing-selection");
        }
        {
            howto_test::recipe_run run({"43"});
            run.frames(60);
            run.shot("marching-ants");
        }
        {
            howto_test::recipe_run run({"44"});
            run.frames(10);
            // A drag from 70, 160 to 420, 335, the button still held: the box covers nine units.
            run.mouse_down(70, 160);
            for (int i = 1; i <= 10; ++i) {
                run.move(70.0f + 35.0f * static_cast <float>(i), 160.0f + 17.5f * static_cast <float>(i));
            }
            run.frames(2);
            run.shot("drag-select");
        }
        {
            howto_test::recipe_run run({"45"});
            run.frames(10);
            run.move(300, 172);             // over tile 49, 20: the path's goal
            run.frames(3);
            run.shot("movement-path");
        }
        {
            howto_test::recipe_run run({"46"});
            run.frames(30);
            run.shot("movement-range");
        }
        {
            howto_test::recipe_run run({"47"});
            run.frames(5);
            run.press(SDL_SCANCODE_F3);     // the overlay on
            run.frames(40);
            run.shot("debug-overlay");
        }
    }
}
