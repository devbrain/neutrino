//
// The ports' screen: as each display starts it, its pixels and rows, its palette in 8 bits and in
// the DAC's 6, the maximum scan line, the start address and line compare, and how present() scans
// it out and fits it.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include <gallery/effect_base.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>
#include <screen/display.hh>
#include <screen/screen.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

using demoscene::dac_color;
using demoscene::dac_palette;
using demoscene::display;

[[nodiscard]] const neutrino::color& at(const std::vector <neutrino::color>& px, int width, int x, int y) {
    return px[static_cast <std::size_t>(y * width + x)];
}

/// A palette entry set from a bare {r, g, b}, which names neither a colour nor a dac_color.
template <typename S>
concept takes_bare_components = requires(S& s) { s.set_palette_color(0, {1, 2, 3}); };
template <typename S>
concept takes_dac_color = requires(S& s) { s.set_palette_color(0, dac_color{1, 2, 3}); };
template <typename S>
concept takes_color = requires(S& s) { s.set_palette_color(0, neutrino::color{1, 2, 3}); };

static_assert(!takes_bare_components <demoscene::screen>);
static_assert(takes_dac_color <demoscene::screen>);
static_assert(takes_color <demoscene::screen>);

} // namespace

TEST_SUITE("demoscene::lib::screen") {
    TEST_CASE("a screen starts as its display: its size and centre, every pixel 0, the display's palette") {
        launcher_run run({});                   // the canvas needs the application
        struct start {
            std::string_view name;
            const display& d;
            int width, height;
        };
        for (const start& s : {start{"mode_13h", demoscene::mode_13h, 320, 200},
                               start{"unchained_80x400", demoscene::unchained_80x400, 80, 400},
                               start{"unchained_320x800", demoscene::unchained_320x800, 320, 800},
                               start{"mode_x", demoscene::mode_x, 320, 819},
                               start{"mode_q", demoscene::mode_q, 256, 256},
                               start{"vga_640x480", demoscene::vga_640x480, 640, 480},
                               start{"window_320x240", demoscene::window_320x240, 320, 240},
                               start{"mode_13h_framework", demoscene::mode_13h_framework, 320, 200},
                               start{"window_320x200", demoscene::window_320x200, 320, 200}}) {
            CAPTURE(s.name);
            const demoscene::screen screen = demoscene::screen::create(s.d);
            CHECK(screen.size() == neutrino::dim{s.width, s.height});
            CHECK(screen.width() == s.width);
            CHECK(screen.height() == s.height);
            CHECK(screen.centre() == neutrino::point{s.width / 2, s.height / 2});
            CHECK(screen.pixels().size() == static_cast <std::size_t>(s.width * s.height));
            CHECK(std::ranges::all_of(screen.pixels(), [](std::uint8_t c) { return c == 0; }));
        }
        const neutrino::palette bios = neutrino::vga_palette();
        for (const display* d : {&demoscene::mode_13h, &demoscene::unchained_80x400, &demoscene::unchained_320x800,
                                 &demoscene::mode_x, &demoscene::mode_q, &demoscene::vga_640x480}) {
            const demoscene::screen screen = demoscene::screen::create(*d);
            for (int i = 0; i < 256; ++i) {
                CAPTURE(i);
                REQUIRE(screen.get_palette_color(i) == bios.get_color(static_cast <std::size_t>(i)));
            }
        }
        const demoscene::screen window = demoscene::screen::create(demoscene::window_320x240);
        for (int i = 0; i < 256; ++i) {
            CAPTURE(i);
            REQUIRE(window.get_palette_color(i) == neutrino::color(0, 0, 0));
        }
        // oldskewlish's own: not the BIOS's 0x0000aa, 0x00aa00 and 0xff55ff at 1, 2 and 13
        for (const display* d : {&demoscene::mode_13h_framework, &demoscene::window_320x200}) {
            const demoscene::screen screen = demoscene::screen::create(*d);
            CHECK(screen.get_palette_color(0) == neutrino::color(0, 0, 0));
            CHECK(screen.get_palette_color(1) == neutrino::color(0x00, 0x02, 0xaa));
            CHECK(screen.get_palette_color(2) == neutrino::color(0x14, 0xaa, 0x00));
            CHECK(screen.get_palette_color(13) == neutrino::color(0xfd, 0x55, 0xff));
            CHECK(screen.get_palette_color(15) == neutrino::color(0xff, 0xff, 0xff));
            CHECK(screen.get_palette_color(255) == neutrino::color(0, 0, 0));
        }
    }

    TEST_CASE("a display not a whole number of its pixels, or that scans or ticks wrongly, makes no screen") {
        launcher_run run({});
        const auto refused = [](void (*change)(display&)) {
            display d = demoscene::mode_13h;
            change(d);
            CHECK_THROWS_AS(static_cast <void>(demoscene::screen::create(d)), std::invalid_argument);
        };
        refused([](display& d) { d.shown = {300, 200}; });      // 320 pixels across 300
        refused([](display& d) { d.scanlines = 300; });         // 1.5 scanlines a row of the picture
        refused([](display& d) { d.scanlines = 100; });         // fewer scanlines than rows
        refused([](display& d) { d.scanlines = 0; });
        refused([](display& d) { d.size = {0, 200}; });
        refused([](display& d) { d.shown = {320, 0}; });
        refused([](display& d) { d.max_scan_line = -1; });
        refused([](display& d) { d.max_scan_line = 0; });       // rows from partway down a picture row
        refused([](display& d) { d.max_scan_line = 32; });
        refused([](display& d) { d.per_second = 0; });
        display fine = demoscene::mode_13h;
        fine.max_scan_line = 3;
        CHECK(demoscene::screen::create(fine).width() == 320);
    }

    TEST_CASE("pixels are row after row; row(y) is one; draw_point clips; get_index is 0 off the screen") {
        launcher_run run({});
        demoscene::screen screen = demoscene::screen::create(demoscene::mode_q);
        screen.draw_point(3, 2, 7);
        screen.draw_point(255, 255, 9);
        CHECK(screen.pixels()[2 * 256 + 3] == 7);
        CHECK(screen.pixels().back() == 9);
        CHECK(screen.row(2).size() == 256);
        CHECK(screen.row(2)[3] == 7);
        CHECK(screen.row(2).data() == screen.pixels().data() + 2 * 256);
        CHECK(screen.get_index(3, 2) == 7);
        CHECK(screen.get_index(255, 255) == 9);
        screen.draw_point(neutrino::point{4, 2}, 8);
        CHECK(screen.get_index(4, 2) == 8);
        CHECK(screen.get_index(neutrino::point{4, 2}) == 8);
        screen.draw_point(neutrino::point{-1, 2}, 8);
        CHECK(screen.get_index(neutrino::point{-1, 2}) == 0);
        for (const auto& [x, y] : {std::pair{-1, 0}, std::pair{0, -1}, std::pair{256, 0}, std::pair{0, 256}}) {
            CAPTURE(x);
            CAPTURE(y);
            screen.draw_point(x, y, 5);
            CHECK(screen.get_index(x, y) == 0);
        }
        CHECK(std::ranges::count(screen.pixels(), std::uint8_t{5}) == 0);
        CHECK(std::ranges::count(screen.pixels(), std::uint8_t{8}) == 1);
        CHECK_THROWS_AS(static_cast <void>(screen.row(-1)), std::out_of_range);
        CHECK_THROWS_AS(static_cast <void>(screen.row(256)), std::out_of_range);
        const demoscene::screen& shown_screen = screen;
        CHECK(shown_screen.row(255)[255] == 9);
        CHECK_THROWS_AS(static_cast <void>(shown_screen.row(256)), std::out_of_range);
        screen.clear(4);
        CHECK(std::ranges::count(screen.pixels(), std::uint8_t{4}) == 256 * 256);
        screen.clear();
        CHECK(std::ranges::count(screen.pixels(), std::uint8_t{0}) == 256 * 256);
    }

    TEST_CASE("a colour sets an entry's 8 bits; a dac_color its 6, which the display shows as it scales them") {
        launcher_run run({});
        // the DAC keeps a byte's low 6 bits
        CHECK(dac_color(64 + 10, 128 + 20, 255) == dac_color(10, 20, 63));
        demoscene::screen vga = demoscene::screen::create(demoscene::mode_13h);
        vga.set_palette_color(5, dac_color(10, 20, 63));
        CHECK(vga.get_palette_color(5) == neutrino::color(40, 81, 255));        // 63 is 255
        vga.set_palette_color(6, neutrino::color(1, 2, 3));
        CHECK(vga.get_palette_color(6) == neutrino::color(1, 2, 3));
        demoscene::screen window = demoscene::screen::create(demoscene::window_320x240);
        window.set_palette_color(5, dac_color(10, 20, 63));
        CHECK(window.get_palette_color(5) == neutrino::color(40, 80, 252));     // shifted: 63 is 252
        for (const int index : {-1, 256}) {
            CAPTURE(index);
            CHECK_THROWS_AS(vga.set_palette_color(index, neutrino::color(1, 2, 3)), std::out_of_range);
            CHECK_THROWS_AS(vga.set_palette_color(index, dac_color(1, 2, 3)), std::out_of_range);
            CHECK_THROWS_AS(static_cast <void>(vga.get_palette_color(index)), std::out_of_range);
        }
        vga.set_palette_color(0, dac_color(63, 0, 0));
        vga.set_palette_color(255, dac_color(0, 63, 0));
        CHECK(vga.get_palette_color(0) == neutrino::color(255, 0, 0));
        CHECK(vga.get_palette_color(255) == neutrino::color(0, 255, 0));
        // what is shown is the entry
        vga.clear(5);
        const std::vector <neutrino::color> px = screen_shot(run, vga, {320, 200});
        CHECK(std::ranges::count(px, neutrino::color(40, 81, 255)) == 320 * 200);
    }

    TEST_CASE("to_dac_color reads back the dac_color an entry was set from, on either scale") {
        launcher_run run({});
        demoscene::screen vga = demoscene::screen::create(demoscene::mode_13h);
        demoscene::screen window = demoscene::screen::create(demoscene::window_320x240);
        for (int v = 0; v <= 63; ++v) {
            CAPTURE(v);
            const dac_color c(v, 63 - v, v / 2);
            vga.set_palette_color(v, c);
            window.set_palette_color(v, c);
            CHECK(demoscene::to_dac_color(vga.get_palette_color(v)) == c);
            CHECK(demoscene::to_dac_color(window.get_palette_color(v)) == c);
        }
        // an 8-bit colour reads back as its top 6 bits
        CHECK(demoscene::to_dac_color(neutrino::color(255, 3, 128)) == dac_color(63, 0, 32));
        // a picture's palette as the DAC's entries
        std::array <neutrino::color, 256> picture{};
        picture[0] = neutrino::color(4, 8, 255);
        picture[255] = neutrino::color(7, 0, 1);
        const dac_palette entries = demoscene::to_dac_colors(picture);
        CHECK(entries[0] == dac_color(1, 2, 63));
        CHECK(entries[1] == dac_color(0, 0, 0));
        CHECK(entries[255] == dac_color(1, 0, 0));
    }

    TEST_CASE("set_palette writes a run of entries, 8 or 6 bits, or a whole palette with black past its end") {
        launcher_run run({});
        demoscene::screen vga = demoscene::screen::create(demoscene::mode_13h);
        const std::vector <neutrino::color> colors{neutrino::color(1, 2, 3), neutrino::color(4, 5, 6)};
        vga.set_palette(254, colors);
        CHECK(vga.get_palette_color(253) == neutrino::vga_palette().get_color(253));
        CHECK(vga.get_palette_color(254) == neutrino::color(1, 2, 3));
        CHECK(vga.get_palette_color(255) == neutrino::color(4, 5, 6));
        const std::vector <dac_color> entries{dac_color(63, 0, 0), dac_color(0, 63, 0), dac_color(0, 0, 63)};
        vga.set_palette(0, entries);
        CHECK(vga.get_palette_color(0) == neutrino::color(255, 0, 0));
        CHECK(vga.get_palette_color(2) == neutrino::color(0, 0, 255));
        CHECK(vga.get_palette_color(3) == neutrino::vga_palette().get_color(3));
        demoscene::screen window = demoscene::screen::create(demoscene::window_320x240);
        window.set_palette(10, entries);
        CHECK(window.get_palette_color(10) == neutrino::color(252, 0, 0));      // shifted
        // a run that does not fit leaves the palette as it was
        CHECK_THROWS_AS(vga.set_palette(255, colors), std::out_of_range);
        CHECK_THROWS_AS(vga.set_palette(-1, colors), std::out_of_range);
        CHECK_THROWS_AS(vga.set_palette(254, entries), std::out_of_range);
        CHECK(vga.get_palette_color(255) == neutrino::color(4, 5, 6));
        vga.set_palette(256, std::vector <neutrino::color>{});                  // nothing to write
        // a palette of 16: the EGA's colours, then black
        vga.set_palette(neutrino::ega_palette());
        CHECK(vga.get_palette_color(15) == neutrino::ega_palette().get_color(15));
        CHECK(vga.get_palette_color(16) == neutrino::color(0, 0, 0));
        CHECK(vga.get_palette_color(255) == neutrino::color(0, 0, 0));
        vga.set_palette(neutrino::vga_palette());
        for (int i = 0; i < 256; ++i) {
            CAPTURE(i);
            CHECK(vga.get_palette_color(i) == neutrino::vga_palette().get_color(static_cast <std::size_t>(i)));
        }
    }

    TEST_CASE("mode 13h's maximum scan line shows each row on that many scanlines plus one, two a row shown") {
        launcher_run run({});
        for (const auto& [d, value] : {std::pair{&demoscene::mode_13h, 1}, std::pair{&demoscene::mode_13h, 3},
                                       std::pair{&demoscene::mode_13h, 7}, std::pair{&demoscene::mode_13h_framework, 1},
                                       std::pair{&demoscene::mode_13h_framework, 3}}) {
            CAPTURE(value);
            CAPTURE(d == &demoscene::mode_13h);
            demoscene::screen screen = demoscene::screen::create(*d);
            screen.set_palette_color(1, dac_color(63, 63, 63));
            screen.set_palette_color(2, dac_color(63, 0, 0));
            screen.set_max_scan_line(value);
            for (int y = 0; y < 200; ++y) {
                std::ranges::fill(screen.row(y), y % 2 == 0 ? 2 : 1);        // red and white by turns
            }
            const std::vector <neutrino::color> px = screen_shot(run, screen, {320, 200});
            for (int y = 0; y < 200; ++y) {
                CAPTURE(y);
                // picture row y: scanlines 2y and 2y + 1
                const bool red = (2 * y / (value + 1)) % 2 == 0;
                CHECK(at(px, 320, 5, y).g == (red ? 0 : 255));
            }
        }
        demoscene::screen screen = demoscene::screen::create(demoscene::mode_13h_framework);
        for (const int value : {-1, 0, 2, 32, 33}) {
            CAPTURE(value);
            CHECK_THROWS_AS(screen.set_max_scan_line(value), std::invalid_argument);
        }
    }

    TEST_CASE("unchained, a byte lights four pixels side by side, a row any scanlines; past memory is black") {
        launcher_run run({});
        demoscene::screen screen = demoscene::screen::create(demoscene::unchained_80x400);
        screen.set_palette_color(1, dac_color(63, 63, 63));
        screen.set_palette_color(2, dac_color(63, 0, 0));
        // cells red and white by turns, across and down
        for (int y = 0; y < 400; ++y) {
            const auto row = screen.row(y);
            for (std::size_t x = 0; x < row.size(); ++x) {
                row[x] = (static_cast <int>(x) + y) % 2 == 0 ? 2 : 1;
            }
        }
        const auto red = [](int cell_x, int cell_y) { return (cell_x + cell_y) % 2 == 0; };
        for (const int value : {1, 6, 31}) {
            CAPTURE(value);
            screen.set_max_scan_line(value);
            const std::vector <neutrino::color> px = screen_shot(run, screen, {320, 400});
            std::size_t wrong = 0;
            for (int y = 0; y < 400; ++y) {
                for (int x = 0; x < 320; ++x) {
                    wrong += at(px, 320, x, y).g != (red(x / 4, y / (value + 1)) ? 0 : 255);
                }
            }
            CHECK(wrong == 0);
        }
        CHECK_THROWS_AS(screen.set_max_scan_line(32), std::invalid_argument);
        // a row a scanline, from row 0: the screen's 400 rows fill the picture exactly; a display
        // whose rows run out before the scanlines do shows black past them
        screen.set_max_scan_line(0);
        CHECK(at(screen_shot(run, screen, {320, 400}), 320, 0, 399).g == 255);
        display shallow = demoscene::unchained_80x400;
        shallow.size = {80, 100};
        demoscene::screen short_screen = demoscene::screen::create(shallow);
        short_screen.set_palette_color(1, dac_color(63, 63, 63));
        short_screen.clear(1);
        short_screen.set_max_scan_line(0);
        const std::vector <neutrino::color> px = screen_shot(run, short_screen, {320, 400});
        CHECK(at(px, 320, 0, 99) == neutrino::color(255, 255, 255));
        CHECK(at(px, 320, 0, 100) == neutrino::color(0, 0, 0));
        CHECK(at(px, 320, 319, 399) == neutrino::color(0, 0, 0));
    }

    TEST_CASE("the start address picks the pixel the display starts at; after the line compare, memory's first") {
        launcher_run run({});
        demoscene::screen screen = demoscene::screen::create(demoscene::unchained_320x800);
        // entry i its own colour; row y of memory entry 1 + y % 255, so entry 0 is only past memory
        for (int i = 0; i < 256; ++i) {
            screen.set_palette_color(i, dac_color(static_cast <std::uint8_t>(i & 63),
                                                  static_cast <std::uint8_t>((i >> 6) * 21), 0));
        }
        for (int y = 0; y < 800; ++y) {
            std::ranges::fill(screen.row(y), static_cast <std::uint8_t>(1 + y % 255));
        }
        screen.row(10)[319] = 0;                // the last pixel of row 10, to see a start mid-row
        const auto colour = [&](int entry) { return screen.get_palette_color(entry); };
        const auto row_colour = [&](int row) { return row < 800 ? colour(1 + row % 255) : colour(0); };
        // it starts with mode 13h's maximum scan line, a row two scanlines
        {
            const std::vector <neutrino::color> px = screen_shot(run, screen, {320, 400});
            std::size_t wrong = 0;
            for (int s = 0; s < 400; ++s) {
                wrong += at(px, 320, 7, s) != row_colour(s / 2);
            }
            CHECK(wrong == 0);
        }
        // mid-row: each scanline starts 8 pixels on, so the next row's first pixels end it
        screen.set_max_scan_line(0);
        screen.set_start_address(10 * 320 + 8);
        {
            const std::vector <neutrino::color> px = screen_shot(run, screen, {320, 400});
            CHECK(at(px, 320, 0, 0) == row_colour(10));
            CHECK(at(px, 320, 310, 0) == row_colour(10));
            CHECK(at(px, 320, 311, 0) == colour(0));                // row 10's last pixel
            CHECK(at(px, 320, 312, 0) == row_colour(11));
            CHECK(at(px, 320, 312, 1) == row_colour(12));
        }
        // the rows past memory's end are entry 0, over what the last picture showed; with mode
        // 13h's maximum scan line, a row is two
        screen.set_start_address(500 * 320);
        for (const int value : {0, 1}) {
            CAPTURE(value);
            screen.set_max_scan_line(value);
            const std::vector <neutrino::color> px = screen_shot(run, screen, {320, 400});
            std::size_t wrong = 0;
            for (int s = 0; s < 400; ++s) {
                wrong += at(px, 320, 7, s) != row_colour(500 + s / (value + 1));
            }
            CHECK(wrong == 0);
        }
        // a start 5 pixels before the end: those 5, then entry 0
        screen.set_max_scan_line(0);
        screen.set_start_address(320 * 800 - 5);
        {
            const std::vector <neutrino::color> px = screen_shot(run, screen, {320, 400});
            CHECK(at(px, 320, 4, 0) == row_colour(799));
            CHECK(at(px, 320, 5, 0) == colour(0));
            CHECK(at(px, 320, 319, 0) == colour(0));
            CHECK(at(px, 320, 0, 1) == colour(0));
        }
        // the line compare: scanlines past 99 from memory's first pixel, their rows from 0 again
        screen.set_start_address(300 * 320);
        screen.set_line_compare(99);
        for (const int value : {0, 1}) {
            CAPTURE(value);
            screen.set_max_scan_line(value);
            const std::vector <neutrino::color> px = screen_shot(run, screen, {320, 400});
            std::size_t wrong = 0;
            for (int s = 0; s < 400; ++s) {
                const int row = s <= 99 ? 300 + s / (value + 1) : (s - 100) / (value + 1);
                wrong += at(px, 320, 100, s) != row_colour(row);
            }
            CHECK(wrong == 0);
        }
        // the last scanline or more: no split
        screen.set_max_scan_line(0);
        for (const int scanline : {399, 1023}) {
            CAPTURE(scanline);
            screen.set_line_compare(scanline);
            CHECK(at(screen_shot(run, screen, {320, 400}), 320, 0, 399) == row_colour(699));
        }
        for (const int pixel : {-1, 320 * 800}) {
            CAPTURE(pixel);
            CHECK_THROWS_AS(screen.set_start_address(pixel), std::out_of_range);
        }
        for (const int scanline : {-1, 1024}) {
            CAPTURE(scanline);
            CHECK_THROWS_AS(screen.set_line_compare(scanline), std::out_of_range);
        }
        CHECK_NOTHROW(screen.set_start_address(320 * 800 - 1));
        CHECK_NOTHROW(screen.set_line_compare(0));
    }

    TEST_CASE("unchained_80x400's start address counts cells, and mode 13h's split falls on a row shown") {
        launcher_run run({});
        {
            demoscene::screen screen = demoscene::screen::create(demoscene::unchained_80x400);
            screen.set_palette_color(1, dac_color(63, 63, 63));
            screen.set_max_scan_line(0);
            std::ranges::fill(screen.row(3), std::uint8_t{1});
            screen.set_start_address(3 * 80);
            const std::vector <neutrino::color> px = screen_shot(run, screen, {320, 400});
            CHECK(at(px, 320, 0, 0) == neutrino::color(255, 255, 255));
            CHECK(at(px, 320, 319, 0) == neutrino::color(255, 255, 255));
            CHECK(at(px, 320, 0, 1) == neutrino::color(0, 0, 0));
            // every cell lit, then a start mid-way along the last row: its last 40 cells, 160
            // pixels, then entry 0 over what the picture showed
            screen.clear(1);
            screen.set_start_address(0);
            CHECK(at(screen_shot(run, screen, {320, 400}), 320, 200, 399) == neutrino::color(255, 255, 255));
            screen.set_start_address(399 * 80 + 40);
            const std::vector <neutrino::color> end = screen_shot(run, screen, {320, 400});
            CHECK(at(end, 320, 159, 0) == neutrino::color(255, 255, 255));
            CHECK(at(end, 320, 160, 0) == neutrino::color(0, 0, 0));
            CHECK(at(end, 320, 319, 0) == neutrino::color(0, 0, 0));
            CHECK(at(end, 320, 0, 1) == neutrino::color(0, 0, 0));
            CHECK(at(end, 320, 200, 399) == neutrino::color(0, 0, 0));
        }
        // mode 13h: 200 rows on 400 scanlines, the split after scanline 99 from picture row 50
        demoscene::screen screen = demoscene::screen::create(demoscene::mode_13h);
        screen.set_palette_color(1, dac_color(63, 63, 63));
        screen.set_palette_color(2, dac_color(63, 0, 0));
        screen.clear(2);
        std::ranges::fill(screen.row(0), std::uint8_t{1});
        screen.set_line_compare(99);
        const std::vector <neutrino::color> px = screen_shot(run, screen, {320, 200});
        CHECK(at(px, 320, 0, 0) == neutrino::color(255, 255, 255));
        CHECK(at(px, 320, 0, 49) == neutrino::from_vga6(63, 0, 0));
        CHECK(at(px, 320, 0, 50) == neutrino::color(255, 255, 255));
        CHECK(at(px, 320, 0, 51) == neutrino::from_vga6(63, 0, 0));
    }

    TEST_CASE("Mode Q and 640x480 show a pixel a pixel, stretched to the viewport") {
        launcher_run run({});
        for (const display* d : {&demoscene::mode_q, &demoscene::vga_640x480}) {
            demoscene::screen screen = demoscene::screen::create(*d);
            CAPTURE(screen.width());
            screen.set_palette_color(1, dac_color(63, 63, 63));
            screen.draw_point(1, 0, 1);
            screen.draw_point(screen.width() - 1, screen.height() - 1, 1);
            const std::vector <neutrino::color> px = screen_shot(run, screen, screen.size());
            CHECK(std::ranges::count(px, neutrino::color(255, 255, 255)) == 2);
            CHECK(at(px, screen.width(), 1, 0) == neutrino::color(255, 255, 255));
            CHECK(at(px, screen.width(), screen.width() - 1, screen.height() - 1) == neutrino::color(255, 255, 255));
            // twice the size: each pixel 2x2
            const neutrino::dim twice{2 * screen.width(), 2 * screen.height()};
            CHECK(std::ranges::count(screen_shot(run, screen, twice), neutrino::color(255, 255, 255)) == 8);
        }
    }

    TEST_CASE("mode X shows 240 rows from its start address, a row two scanlines, a page 240 rows on") {
        launcher_run run({});
        demoscene::screen screen = demoscene::screen::create(demoscene::mode_x);
        screen.set_palette_color(1, dac_color(63, 63, 63));
        screen.draw_point(5, 239, 1);           // the first page's last row
        screen.draw_point(7, 240, 1);           // the second page's first
        screen.draw_point(319, 818, 1);         // memory's last row
        std::vector <neutrino::color> px = screen_shot(run, screen, {320, 240});
        CHECK(std::ranges::count(px, neutrino::color(255, 255, 255)) == 1);
        CHECK(at(px, 320, 5, 239) == neutrino::color(255, 255, 255));
        screen.set_start_address(240 * 320);
        px = screen_shot(run, screen, {320, 240});
        CHECK(std::ranges::count(px, neutrino::color(255, 255, 255)) == 1);
        CHECK(at(px, 320, 7, 0) == neutrino::color(255, 255, 255));
        // twice the size: each pixel 2x2, a row its two scanlines
        CHECK(std::ranges::count(screen_shot(run, screen, {640, 480}), neutrino::color(255, 255, 255)) == 4);
        screen.set_start_address(579 * 320);
        CHECK(at(screen_shot(run, screen, {320, 240}), 320, 319, 239) == neutrino::color(255, 255, 255));
    }

    TEST_CASE("RETRO's screen shows at 4:3, as large as the viewport holds, with bars at its sides or ends") {
        launcher_run run({});
        demoscene::screen screen = demoscene::screen::create(demoscene::window_320x240);
        screen.set_palette_color(1, neutrino::color(255, 255, 255));
        screen.pixels().front() = 1;
        screen.pixels().back() = 1;
        const auto lit = [](const std::vector <neutrino::color>& px, int width, int x, int y) {
            const neutrino::color& c = at(px, width, x, y);
            return c.r != 0 || c.g != 0 || c.b != 0;
        };
        const auto row_black = [&lit](const std::vector <neutrino::color>& px, int width, int y) {
            for (int x = 0; x < width; ++x) {
                if (lit(px, width, x, y)) {
                    return false;
                }
            }
            return true;
        };
        // Narrower than 4:3: 240x180 in the middle, bars above and below
        const std::vector <neutrino::color> narrow = screen_shot(run, screen, {240, 240});
        CHECK(lit(narrow, 240, 0, 30));
        CHECK(lit(narrow, 240, 239, 209));
        CHECK(row_black(narrow, 240, 29));
        CHECK(row_black(narrow, 240, 210));
        // Wider: 320x240 in the middle, bars at the sides
        const std::vector <neutrino::color> wide = screen_shot(run, screen, {400, 240});
        CHECK(lit(wide, 400, 40, 0));
        CHECK(lit(wide, 400, 359, 239));
        CHECK_FALSE(lit(wide, 400, 39, 0));
        CHECK_FALSE(lit(wide, 400, 360, 239));
        // Exactly 4:3: the whole viewport
        const std::vector <neutrino::color> exact = screen_shot(run, screen, {320, 240});
        CHECK(lit(exact, 320, 0, 0));
        CHECK(lit(exact, 320, 319, 239));
    }

    TEST_CASE("a screen moved keeps its pixels, palette, start address and split; the one moved from is 0x0") {
        launcher_run run({});
        demoscene::screen screen = demoscene::screen::create(demoscene::mode_13h);
        screen.draw_point(10, 10, 3);
        screen.set_palette_color(3, dac_color(1, 2, 3));
        screen.set_start_address(5 * 320);      // row 10 shows as row 5
        screen.set_line_compare(199);           // picture rows 100 on show memory's from row 0
        demoscene::screen moved = std::move(screen);
        CHECK(moved.get_index(10, 10) == 3);
        CHECK(moved.get_palette_color(3) == neutrino::from_vga6(1, 2, 3));
        const auto moved_from = [](demoscene::screen& s) {
            CHECK(s.size() == neutrino::dim{0, 0});
            CHECK(s.pixels().empty());
            s.draw_point(0, 0, 1);
            CHECK(s.get_index(0, 0) == 0);
            s.clear(1);
            CHECK_THROWS_AS(static_cast <void>(s.row(0)), std::out_of_range);
            CHECK_THROWS_AS(s.set_start_address(0), std::out_of_range);
            CHECK_THROWS_AS(s.present({0, 0, 320, 200}), std::logic_error);
        };
        moved_from(screen);                     // NOLINT(bugprone-use-after-move): what a move leaves
        demoscene::screen assigned = demoscene::screen::create(demoscene::mode_q);
        assigned = std::move(moved);
        CHECK(assigned.size() == neutrino::dim{320, 200});
        CHECK(assigned.get_index(10, 10) == 3);
        moved_from(moved);                      // NOLINT(bugprone-use-after-move)
        // the screen moved to shows, from the start address and with the split moved with it
        const std::vector <neutrino::color> px = screen_shot(run, assigned, {320, 200});
        CHECK(at(px, 320, 10, 5) == neutrino::from_vga6(1, 2, 3));
        CHECK(at(px, 320, 10, 10) == neutrino::color(0, 0, 0));
        CHECK(at(px, 320, 10, 110) == neutrino::from_vga6(1, 2, 3));
    }

    TEST_CASE("the offset is what a row starts on from the one before; a hook sets it from its scanline on; "
              "a screen moved takes both") {
        launcher_run run({});
        demoscene::screen screen = demoscene::screen::create(demoscene::mode_13h);
        // row y of memory entry 1 + y
        for (int i = 0; i < 256; ++i) {
            screen.set_palette_color(i, dac_color(static_cast <std::uint8_t>(i & 63),
                                                  static_cast <std::uint8_t>((i >> 6) * 21), 0));
        }
        for (int y = 0; y < 200; ++y) {
            std::ranges::fill(screen.row(y), static_cast <std::uint8_t>(1 + y));
        }
        const auto row_colour = [&](int row) { return screen.get_palette_color(row < 200 ? 1 + row : 0); };
        const auto rows_shown = [&] {
            const std::vector <neutrino::color> px = screen_shot(run, screen, {320, 200});
            std::vector <int> rows;
            for (int y = 0; y < 200; ++y) {
                int row = 0;
                while (row <= 200 && at(px, 320, 5, y) != row_colour(row)) {
                    ++row;
                }
                rows.push_back(row);
            }
            return rows;
        };
        std::vector <int> want(200);
        for (int y = 0; y < 200; ++y) {
            want[static_cast <std::size_t>(y)] = y;
        }
        CHECK(rows_shown() == want);            // it starts as the width
        screen.set_offset(0);
        CHECK(rows_shown() == std::vector <int>(200, 0));
        screen.set_offset(640);                 // every other row; past memory, entry 0
        for (int y = 0; y < 200; ++y) {
            want[static_cast <std::size_t>(y)] = std::min(2 * y, 200);
        }
        CHECK(rows_shown() == want);
        // a row a scanline before scanline 7, none from it: rows 1 to 3 start at scanlines 2, 4
        // and 6, the rows after 3 repeat it
        screen.on_horizontal_retrace([](demoscene::screen& s, int scanline) {
            s.set_offset(scanline < 7 ? 320 : 0);
        });
        for (int y = 0; y < 200; ++y) {
            want[static_cast <std::size_t>(y)] = std::min(y, 3);
        }
        CHECK(rows_shown() == want);
        // from scanline 8 on: row 4 starts at scanline 8, so it repeats row 3 as well
        screen.on_horizontal_retrace([](demoscene::screen& s, int scanline) {
            s.set_offset(scanline < 8 ? 320 : 0);
        });
        CHECK(rows_shown() == want);
        screen.on_horizontal_retrace({});       // the offset as the hook left it
        CHECK(rows_shown() == std::vector <int>(200, 0));
        // moved to another screen and assigned back, it keeps its offset and its hook
        const auto moved_back = [&screen] {
            demoscene::screen moved = std::move(screen);
            screen = std::move(moved);
        };
        moved_back();
        CHECK(rows_shown() == std::vector <int>(200, 0));
        screen.on_horizontal_retrace([](demoscene::screen& s, int scanline) {
            s.set_offset(scanline < 7 ? 320 : 0);
        });
        moved_back();
        CHECK(rows_shown() == want);
        screen.on_horizontal_retrace({});
        CHECK_THROWS_AS(screen.set_offset(-1), std::out_of_range);
    }
}
