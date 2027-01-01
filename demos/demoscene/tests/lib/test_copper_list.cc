//
// The copper list Bas's copper programs write in the horizontal retrace.
//
#include <doctest/doctest.h>

#include <cstdint>
#include <stdexcept>

#include <neutrino/video/image/palette.hh>

#include <screen/copper_list.hh>
#include <text/text_mode_canvas.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::lib::copper_list") {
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
        CHECK(shows(screen, 0, 0, black));      // the first frame has none before it: the BIOS's entry 0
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

    TEST_CASE("a list of no lines shows the entry's colour all down the screen, and goes with its hook") {
        launcher_run run({});
        demoscene::text_mode_canvas screen = demoscene::text_mode_canvas::create(demoscene::text_mode::vga_80x25);
        screen.clear(demoscene::text_cell{' ', 0x00});
        const neutrino::color red = neutrino::from_vga6(63, 0, 0);
        const neutrino::color green = neutrino::from_vga6(0, 63, 0);
        screen.set_palette_color(0, red);
        {
            demoscene::copper_list copper(screen, 0, 0);
            screen.set_palette_color(0, green);     // after the list was made: not what it holds
            copper.finish_frame();
            screen.scan_out();
            CHECK(shows(screen, 0, 0, red));
            CHECK(shows(screen, 0, 399, red));
        }
        screen.set_palette_color(0, green);
        screen.scan_out();                      // no hook left to write the entry
        CHECK(shows(screen, 0, 0, green));
        CHECK(shows(screen, 0, 399, green));
    }

    TEST_CASE("a list on two entries sets both each scanline, each from its own lines and colour") {
        launcher_run run({});
        demoscene::text_mode_canvas screen = demoscene::text_mode_canvas::create(demoscene::text_mode::vga_80x25);
        // Colour 1 on colour 0: the left half of the cell lit, the right half not
        const std::uint8_t half[16] = {0xf0, 0xf0, 0xf0, 0xf0, 0xf0, 0xf0, 0xf0, 0xf0,
                                       0xf0, 0xf0, 0xf0, 0xf0, 0xf0, 0xf0, 0xf0, 0xf0};
        screen.set_glyph(1, half);
        screen.clear(demoscene::text_cell{1, 0x01});
        demoscene::copper_list copper(screen, 0, 2, 2);
        copper.lines(0)[0] = demoscene::dac_color(63, 0, 0);
        copper.lines(0)[1] = demoscene::dac_color(0, 63, 0);
        copper.lines(1)[0] = demoscene::dac_color(63, 63, 0);
        copper.lines(1)[1] = demoscene::dac_color(0, 63, 63);
        copper.finish_frame();
        screen.scan_out();
        CHECK(shows(screen, 4, 0, neutrino::from_vga6(0, 0, 0)));     // the BIOS's entry 0, right
        CHECK(shows(screen, 0, 0, neutrino::from_vga6(0, 0, 42)));    // and its entry 1, left
        CHECK(shows(screen, 4, 1, neutrino::from_vga6(63, 0, 0)));
        CHECK(shows(screen, 0, 1, neutrino::from_vga6(63, 63, 0)));
        CHECK(shows(screen, 4, 399, neutrino::from_vga6(0, 63, 0)));
        CHECK(shows(screen, 0, 399, neutrino::from_vga6(0, 63, 63)));
        copper.resize(1);
        CHECK(copper.lines(1).size() == 1);
        CHECK_THROWS_AS(static_cast <void>(copper.lines(2)), std::out_of_range);
        CHECK_THROWS_AS(demoscene::copper_list(screen, 255, 1, 2), std::out_of_range);
        CHECK_THROWS_AS(demoscene::copper_list(screen, 0, 1, 0), std::out_of_range);
    }
}
