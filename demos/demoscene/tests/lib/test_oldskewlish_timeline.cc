//
// Pierre-Jean Turpeau's framework: its timeline.
//
#include <doctest/doctest.h>

#include <stdexcept>

#include <runtime/oldskewlish_timeline.hh>

TEST_SUITE("demoscene::lib::oldskewlish_timeline") {
    TEST_CASE("the timeline counts from its first update, reports what it reached, and jumps back") {
        demoscene::oldskewlish_timeline t;
        t.update(1000);
        CHECK(t.now() == 0);
        t.update(1500);
        CHECK(t.now() == 500);
        CHECK(t.progress(400, 200) == 0.5f);
        CHECK(t.progress(500, 100) == 0.0f);
        CHECK(t.progress(0, 500) == 1.0f);
        CHECK_FALSE(t.progress(0, 499).has_value());
        CHECK_FALSE(t.progress(600, 100).has_value());
        CHECK_THROWS_AS(static_cast <void>(t.progress(500, 0)), std::invalid_argument);
        CHECK(t.reached(500));
        CHECK(t.reached(1));
        CHECK_FALSE(t.reached(501));
        CHECK_FALSE(t.reached(0));                              // it was at 0 before
        t.update(1600);
        CHECK_FALSE(t.reached(500));                            // passed in the update before
        t.jump(3000, 700);                                      // not there yet: nothing
        t.update(1700);
        CHECK(t.now() == 700);
        t.jump(3000, 700);
        t.update(2000);                                         // starts again, at 3000
        CHECK(t.now() == 3000);
        CHECK(t.reached(3000));
        t.update(2250);
        CHECK(t.now() == 3250);
    }
}
