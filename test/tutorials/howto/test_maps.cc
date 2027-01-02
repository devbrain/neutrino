//
// How-to > Maps: its recipes run headless in their launcher (recipes.hh).
//
#include <doctest/doctest.h>

#include <recipes.hh>

#include <SDL3/SDL.h>

namespace {
    // The wheel turned @p notches away from the player (zoom in) with the mouse at @p x, @p y in
    // render units (the window is twice as large), and one frame run.
    void turn_wheel(howto_test::recipe_run& run, float x, float y, int notches) {
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_WHEEL;
        e.wheel.y = static_cast <float>(notches);
        e.wheel.integer_y = notches;
        e.wheel.mouse_x = 2 * x;
        e.wheel.mouse_y = 2 * y;
        SDL_PushEvent(&e);
        run.frames(1);
    }
}

TEST_SUITE("howto::maps") {
    TEST_CASE("the recipes are cards 31 to 37; each opens, runs and goes back on Escape") {
        howto_test::check_recipes({31, 32, 33, 34, 35, 36, 37});
    }

    TEST_CASE("the page's pictures" * doctest::skip()) {
        SUBCASE("map-view") {
            howto_test::recipe_run run({"31"});
            run.frames(30);
            run.shot("map-view");
        }
        SUBCASE("scrolling") {
            // Three notches of the wheel with the mouse on the mountains' edge: zoom 1.25^3.
            howto_test::recipe_run run({"32"});
            run.frames(10);
            run.move(250, 200);
            for (int i = 0; i < 3; ++i) {
                turn_wheel(run, 250, 200, 1);
                run.frames(2);
            }
            run.frames(20);
            run.shot("scrolling");
        }
        SUBCASE("minimap") {
            // A click on the minimap centres the view on the world point (560, 380).
            howto_test::recipe_run run({"33"});
            run.frames(10);
            run.click(510, 271.5f);
            run.frames(40);
            run.shot("minimap");
        }
        SUBCASE("fog-of-war") {
            // Four seconds of the scout's walk.
            howto_test::recipe_run run({"34"});
            run.frames(240);
            run.shot("fog-of-war");
        }
        SUBCASE("overlays") {
            // 2 hides the cities; they fade out in a sixth of a second.
            howto_test::recipe_run run({"35"});
            run.frames(10);
            run.press(SDL_SCANCODE_2);
            run.frames(30);
            run.shot("overlays");
        }
        SUBCASE("player-colours") {
            howto_test::recipe_run run({"36"});
            run.frames(10);
            run.shot("player-colours");
        }
        SUBCASE("coasts") {
            howto_test::recipe_run run({"37"});
            run.frames(10);
            run.shot("coasts");
        }
    }
}
