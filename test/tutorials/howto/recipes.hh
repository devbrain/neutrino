//
// What the How-to pages' tests share: the recipes' launcher run headless, and the check every
// page makes of its recipes.
//
// A page's pictures are its test's "pictures" case, skipped unless asked for:
//
//     NEUTRINO_TUTORIAL_SHOTS=<folder> bin/neutrino_howto_<page>_tests -tc='*pictures*' --no-skip
//
// writes each picture there as a BMP of the window, 1280 x 720; halved, 640 x 360, as PNGs they
// are the page's pictures in website/static/img/howto/<page>/.
//

#pragma once

#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <howto_launcher.hh>
#include <launcher.hh>
#include <launcher_run.hh>

namespace howto_test {
    using recipe_run = tutorials_test::launcher_run <tutorials::howto_launcher>;

    /// The recipes registered are @p numbers, in order, and each opens from the command line,
    /// runs for about a second, and goes back to the cards on Escape; a second Escape quits.
    inline void check_recipes(const std::vector <int>& numbers) {
        std::vector <int> registered;
        for (const tutorials::tutorial* t : tutorials::all()) {
            registered.push_back(t->part);
        }
        REQUIRE(registered == numbers);
        for (const int number : numbers) {
            CAPTURE(number);
            recipe_run run({std::to_string(number)});
            run.frames(60);
            REQUIRE(run.running());
            run.press(SDL_SCANCODE_ESCAPE);     // the recipe pops itself: the cards
            run.frames(5);
            REQUIRE(run.running());
            run.press(SDL_SCANCODE_ESCAPE);     // the cards pop themselves: the stack is empty
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }
}
