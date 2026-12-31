//
// Card 60, Star Wars Scroller: STARWAR2's frames against its program's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::star_wars_scroller") {
    // Compared with a reference run of the program without its timer, a pass a retrace, the port
    // matched all 398 of its passes; it shows each for two retraces, as the timer made the program
    // do. Black while the first line of text, all spaces, crawls in, the second line's first row
    // on the nearest screen line at pass 49, and from then on the text as it goes away, the same
    // every 160 passes once the five lines have all gone in
    TEST_CASE("STARWAR2 crawls its text away from the viewer, as its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(60);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 400}, {},
                     {{0, 0x53b94dc5}, {95, 0x53b94dc5}, {96, 0x47a2762d}, {97, 0x47a2762d}, {98, 0x6a628339},
                      {150, 0xa68549e1}, {256, 0x436443b5}, {320, 0xd4416549}, {400, 0x009fdb3d},
                      {500, 0x1ae73301}, {640, 0xd4416549}, {793, 0x99530391}, {794, 0x04fbebc5},
                      {795, 0x04fbebc5}});
    }
}
