//
// Card 60, Star Wars Scroller: STARWAR2's frames against its program's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::star_wars_scroller") {
    // Compared with a reference run of the program waiting for each retrace itself, as its timer
    // made it do, the port matched all 398 of its passes, frame n showing pass n + 1. Black while
    // the first line of text, all spaces, crawls in, the second line's first row on the nearest
    // screen line at pass 49, and from then on the text as it goes away, the same every 160 passes
    // once the five lines have all gone in
    TEST_CASE("STARWAR2 crawls its text away from the viewer, as its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(60);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 400}, {},
                     {{0, 0x53b94dc5}, {47, 0x53b94dc5}, {48, 0x47a2762d}, {49, 0x6a628339}, {75, 0xa68549e1},
                      {128, 0x436443b5}, {160, 0xd4416549}, {200, 0x009fdb3d}, {250, 0x1ae73301},
                      {320, 0xd4416549}, {396, 0x99530391}, {397, 0x04fbebc5}});
    }
}
