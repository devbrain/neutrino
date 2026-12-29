//
// The retrace clock that counts a display's frames for the ports.
//
#include <doctest/doctest.h>

#include <neutrino/durations.hh>
#include <retrace_clock.hh>

TEST_SUITE("demoscene::lib::retrace_clock") {
    TEST_CASE("a 60 Hz display's retraces: 6 in a tenth of a second") {
        demoscene::retrace_clock clock(60);
        CHECK(clock.advance(neutrino::sim_duration(0.1f)) == 6);
        CHECK(clock.advance(neutrino::sim_duration(1.0f)) == 8);
    }
}
