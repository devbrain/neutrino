//
// The copper list Bas's copper programs write in the horizontal retrace, and their growing bars.
//
#include <doctest/doctest.h>

#include <neutrino/video/image/palette.hh>

#include <assets/copper_ramps.hh>
#include <screen/copper_list.hh>
#include <text/text_mode_canvas.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::lib::copper_list") {
    TEST_CASE("the growing bars are 1, 2, 3, ... lines high, each from the ramp's first colour") {
        constexpr int expected[] = {0, 0, 1, 0, 1, 2, 0, 1, 2, 3, 0};
        for (int line = 0; line < 11; ++line) {
            CAPTURE(line);
            CHECK(demoscene::growing_band_colour(line) == expected[line]);
        }
        CHECK(demoscene::growing_band_colour(189) == 18);          // COPPER4's last row, in bar 19
        CHECK(demoscene::growing_band_colour(190) == 0);
    }

    TEST_CASE("scanline s shows line s - 1, the last line to the end, and scanline 0 the frame before's") {
        launcher_run run({});                   // the screen's canvas needs the application
        demoscene::text_mode_canvas screen = demoscene::text_mode_canvas::create(demoscene::text_mode::vga_80x25);
        screen.clear(demoscene::text_cell{' ', 0x00});
        demoscene::copper_list copper(screen, 0, 3);
        copper.lines()[0] = demoscene::dac_color(63, 0, 0);
        copper.lines()[1] = demoscene::dac_color(0, 63, 0);
        copper.lines()[2] = demoscene::dac_color(0, 0, 63);
        const neutrino::color black = neutrino::from_vga6(0, 0, 0);
        const neutrino::color red = neutrino::from_vga6(63, 0, 0);
        const neutrino::color green = neutrino::from_vga6(0, 63, 0);
        const neutrino::color blue = neutrino::from_vga6(0, 0, 63);
        copper.finish_frame();
        screen.scan_out();
        CHECK(shows(screen, 0, 0, black));      // the first frame has none before it
        CHECK(shows(screen, 0, 1, red));
        CHECK(shows(screen, 0, 2, green));
        CHECK(shows(screen, 0, 3, blue));
        CHECK(shows(screen, 0, 399, blue));
        screen.scan_out();                      // shown again, the same
        CHECK(shows(screen, 0, 0, black));
        copper.lines()[2] = demoscene::dac_color(63, 63, 0);
        copper.finish_frame();
        screen.scan_out();
        CHECK(shows(screen, 0, 0, blue));       // the frame before's last line, not this one's
        CHECK(shows(screen, 0, 399, neutrino::from_vga6(63, 63, 0)));
        copper.resize(1);
        copper.finish_frame();
        screen.scan_out();
        CHECK(shows(screen, 0, 2, red));
        CHECK(shows(screen, 0, 0, neutrino::from_vga6(63, 63, 0)));
    }

    TEST_CASE("a list of no lines shows scanline 0's colour all down the screen, and goes with its hook") {
        launcher_run run({});
        demoscene::text_mode_canvas screen = demoscene::text_mode_canvas::create(demoscene::text_mode::vga_80x25);
        screen.clear(demoscene::text_cell{' ', 0x00});
        const neutrino::color red = neutrino::from_vga6(63, 0, 0);
        screen.set_palette_color(0, red);
        {
            demoscene::copper_list copper(screen, 0, 0);
            copper.finish_frame();
            screen.scan_out();
            CHECK(shows(screen, 0, 0, neutrino::from_vga6(0, 0, 0)));
            CHECK(shows(screen, 0, 399, neutrino::from_vga6(0, 0, 0)));
        }
        screen.set_palette_color(0, red);
        screen.scan_out();                      // no hook left to write the entry
        CHECK(shows(screen, 0, 0, red));
        CHECK(shows(screen, 0, 399, red));
    }

    TEST_CASE("the copper ramps are COPPER's, COPPER2's and COPPER3's 28 colours") {
        CHECK(demoscene::copper_cyan_ramp.front() == demoscene::dac_color(2, 4, 4));
        CHECK(demoscene::copper_red_ramp[19] == demoscene::dac_color(63, 33, 33));
        CHECK(demoscene::copper_yellow_ramp.back() == demoscene::dac_color(48, 48, 24));
    }
}
