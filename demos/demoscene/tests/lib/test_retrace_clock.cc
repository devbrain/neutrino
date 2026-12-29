//
// The retrace clock that counts a display's frames for the ports.
//
#include <doctest/doctest.h>

#include <neutrino/durations.hh>
#include <screen/retrace_clock.hh>

TEST_SUITE("demoscene::lib::retrace_clock") {
    TEST_CASE("a 60 Hz display's retraces: 6 in a tenth of a second") {
        demoscene::retrace_clock clock(60);
        CHECK(clock.per_second() == 60);
        CHECK(clock.advance(neutrino::sim_duration(0.1f)) == 6);
        CHECK(clock.advance(neutrino::sim_duration(1.0f)) == 8);
    }

    TEST_CASE("the VGA's by default: 70 a second; the fraction of one waits; a long frame catches up 8 at most") {
        demoscene::retrace_clock clock;
        CHECK(clock.per_second() == demoscene::retrace_clock::vga_per_second);
        CHECK(clock.per_second() == 70);
        CHECK(clock.advance(neutrino::sim_duration(0.05f)) == 3);     // 3.5
        CHECK(clock.advance(neutrino::sim_duration(0.05f)) == 4);     // 4.5 with the half
        CHECK(clock.advance(neutrino::sim_duration(1.0f)) == 8);      // 70.5 owed: 8
        CHECK(clock.advance(neutrino::sim_duration(0.0f)) == 0);      // the rest not owed later
    }
}
