//
// How-to > Panels and menus: its recipes run headless in their launcher (recipes.hh).
//
#include <doctest/doctest.h>

#include <recipes.hh>

TEST_SUITE("howto::panels_and_menus") {
    TEST_CASE("the recipes are cards 21 to 27; each opens, runs and goes back on Escape") {
        howto_test::check_recipes({21, 22, 23, 24, 25, 26, 27});
    }

    // The pictures of website/static/img/howto/panels-and-menus/, one subcase each.
    TEST_CASE("the page's pictures" * doctest::skip()) {
        SUBCASE("bevel-button: Fight held down, not yet let go") {
            howto_test::recipe_run run({"21"});
            run.frames(10);
            run.move(320, 227);
            run.mouse_down(320, 227);
            run.frames(10);
            run.shot("bevel-button");
        }
        SUBCASE("nine-slice") {
            howto_test::recipe_run run({"22"});
            run.frames(10);
            run.shot("nine-slice");
        }
        SUBCASE("dialog-open: both dialogs half open") {
            howto_test::recipe_run run({"23"});
            run.frames(37);                     // it opens at 0.5 s, in 0.2 s
            run.shot("dialog-open");
        }
        SUBCASE("typewriter: typed into the second line") {
            howto_test::recipe_run run({"24"});
            run.frames(209);
            run.shot("typewriter");
        }
        SUBCASE("credits: DESIGN at the top of the rising credits") {
            howto_test::recipe_run run({"25"});
            run.frames(700);
            run.shot("credits");
        }
        SUBCASE("tooltip: the pointer rests on the radish in the top-right slot") {
            howto_test::recipe_run run({"26"});
            run.frames(10);
            run.move(604, 38);
            run.frames(40);
            run.shot("tooltip");
        }
        SUBCASE("group-box-tabs: City clicked") {
            howto_test::recipe_run run({"27"});
            run.frames(10);
            run.move(206, 82);
            run.click(206, 82);
            run.frames(10);
            run.shot("group-box-tabs");
        }
    }
}
