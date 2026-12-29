//
// The emulated VGA text screen the text-mode scrollers draw on: its cells and ROM fonts, the CRTC's
// and attribute controller's registers, the DAC, and the scan-out.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <text/rom_glyphs.hh>
#include <text/text_mode_canvas.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

    using demoscene::text_cell;
    using demoscene::text_mode;
    using demoscene::text_mode_canvas;

    constexpr std::uint8_t full_block = 0xDB;

} // namespace

TEST_SUITE("demoscene::lib::text_mode_canvas") {
    TEST_CASE("a cell shows its glyph from the ROM font, in its attribute's colours") {
        launcher_run run({});                   // the canvas needs the application
        for (const text_mode mode : {text_mode::vga_80x25, text_mode::vga_80x50}) {
            CAPTURE(static_cast <int>(mode));
            text_mode_canvas screen = text_mode_canvas::create(mode);
            const int height = screen.glyph_height();
            CHECK(screen.rows() * height == text_mode_canvas::scanlines);
            const demoscene::rom_glyphs rom = demoscene::rom_glyphs::of(
                mode == text_mode::vga_80x25 ? neutrino::bios_font::vga_8x16 : neutrino::bios_font::cga_8x8);
            REQUIRE(rom.height() == height);
            const std::span <const std::uint8_t> a = screen.glyph('A');
            const std::span <const std::uint8_t> rom_a = rom.glyph('A');
            CHECK(std::equal(a.begin(), a.end(), rom_a.begin(), rom_a.end()));
            CHECK(std::any_of(a.begin(), a.end(), [](std::uint8_t row) { return row != 0; }));
            // Yellow on blue: attribute colours 14 and 1, DAC entries 62 and 1.
            screen.write(2, 1, "A", 0x1E);
            screen.scan_out();
            int lit = 0;
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < 8; ++x) {
                    const bool on = (a[static_cast <std::size_t>(y)] << x) & 0x80;
                    CHECK(shows(screen, 16 + x, height + y, on ? ega(62) : ega(1)));
                    lit += on ? 1 : 0;
                }
            }
            CHECK(lit > 0);
            CHECK(shows(screen, 0, 0, ega(0)));    // a grey space: black
        }
    }

    TEST_CASE("the BIOS's DAC entries are the EGA's 64 colours, which a new screen starts with") {
        launcher_run run({});
        CHECK(same_rgb(demoscene::bios_dac_color(0), neutrino::color(0, 0, 0)));
        CHECK(same_rgb(demoscene::bios_dac_color(7), neutrino::from_vga6(42, 42, 42)));
        CHECK(same_rgb(demoscene::bios_dac_color(20), neutrino::from_vga6(42, 21, 0)));     // brown
        CHECK(same_rgb(demoscene::bios_dac_color(59), neutrino::from_vga6(21, 63, 63)));    // light cyan
        CHECK(same_rgb(demoscene::bios_dac_color(63), neutrino::from_vga6(63, 63, 63)));
        CHECK_THROWS_AS(static_cast <void>(demoscene::bios_dac_color(64)), std::out_of_range);
        CHECK_THROWS_AS(static_cast <void>(demoscene::bios_dac_color(-1)), std::out_of_range);
        const text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        for (int i = 0; i < 64; ++i) {
            CAPTURE(i);
            CHECK(screen.get_palette_color(i) == demoscene::bios_dac_color(i));
        }
    }

    TEST_CASE("a split band shows the screen's last rows at the top, pel-panned, memory from 0 below") {
        launcher_run run({});
        const auto setup = [](bool helper) {
            text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
            for (int row = 0; row < screen.rows(); ++row) {
                screen.write(row, row, "row", static_cast <std::uint8_t>(1 + row % 15));
            }
            if (helper) {
                demoscene::set_split_band(screen, 8);
            } else {
                screen.set_start_address(17 * text_mode_canvas::columns);
                screen.set_line_compare(8 * 16);
                screen.set_pixel_panning_mode(demoscene::pixel_panning_mode::above_split);
            }
            screen.set_pel_panning(3);
            screen.scan_out();
            return screen;
        };
        const text_mode_canvas by_helper = setup(true);
        const text_mode_canvas by_hand = setup(false);
        int differ = 0;
        for (int y = 0; y < text_mode_canvas::scanlines; y += 3) {
            for (int x = 0; x < text_mode_canvas::pixel_size.width; x += 2) {
                differ += by_helper.get_pixel(x, y) == by_hand.get_pixel(x, y) ? 0 : 1;
            }
        }
        CHECK(differ == 0);
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        CHECK_THROWS_AS(demoscene::set_split_band(screen, 0), std::out_of_range);
        CHECK_THROWS_AS(demoscene::set_split_band(screen, 26), std::out_of_range);
        CHECK_NOTHROW(demoscene::set_split_band(screen, 25));
    }

    TEST_CASE("row glyphs are dashes: character first + i lit on its row i only") {
        launcher_run run({});
        for (const text_mode mode : {text_mode::vga_80x50, text_mode::vga_80x25}) {
            text_mode_canvas screen = text_mode_canvas::create(mode);
            const int height = screen.glyph_height();
            demoscene::define_row_glyphs(screen, 128, 0x07);
            for (int i = 0; i < height; ++i) {
                const std::span <const std::uint8_t> g = screen.glyph(static_cast <std::uint8_t>(128 + i));
                REQUIRE(g.size() == static_cast <std::size_t>(height));
                for (int row = 0; row < height; ++row) {
                    CHECK(g[static_cast <std::size_t>(row)] == (row == i ? 0x07 : 0x00));
                }
            }
            const std::span <const std::uint8_t> after = screen.glyph(static_cast <std::uint8_t>(128 + height));
            CHECK(std::any_of(after.begin(), after.end(), [](std::uint8_t row) { return row != 0; }));
        }
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        CHECK_THROWS_AS(demoscene::define_row_glyphs(screen, 249, 1), std::out_of_range);
        CHECK_NOTHROW(demoscene::define_row_glyphs(screen, 248, 1));
    }

    TEST_CASE("UTF-8 becomes CP437, '?' for what it lacks and for each broken sequence") {
        CHECK(demoscene::to_cp437("A \u2588\u2580\u2584\u00e9\u263a") == std::string("A \xDB\xDF\xDC\x82\x01"));
        CHECK(demoscene::to_cp437("\u20ac") == "?");
        CHECK(demoscene::to_cp437("\x80" "A") == "?A");             // a stray continuation byte
        CHECK(demoscene::to_cp437("\x80\x80") == "??");
        CHECK(demoscene::to_cp437("\xC1\xBF") == "??");             // never a lead: an overlong 0x7F
        CHECK(demoscene::to_cp437("\xC3" "A") == "?A");             // a sequence cut short
        CHECK(demoscene::to_cp437("\xE2\x96" "A\xE2\x96") == "?A?");
        CHECK(demoscene::to_cp437("\xC0\xFF" "A") == "??A");        // bytes no sequence starts with
    }

    TEST_CASE("the start address picks the memory row the screen starts at") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(0, 3) = text_cell{full_block, 0x0F};
        screen.set_start_address(3 * text_mode_canvas::columns);
        screen.scan_out();
        CHECK(shows(screen, 0, 0, ega(63)));
        CHECK(shows(screen, 0, 3 * 16, ega(0)));
    }

    TEST_CASE("the start address is taken once a frame: set during the scan-out, it shows from the next") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(0, 3) = text_cell{full_block, 0x0F};
        screen.cell(0, 9) = text_cell{full_block, 0x0F};
        screen.on_horizontal_retrace([](text_mode_canvas& s, int scanline) {
            if (scanline == 100) {
                s.set_start_address(3 * text_mode_canvas::columns);
            }
        });
        screen.scan_out();
        CHECK(shows(screen, 0, 3 * 16, ega(63)));      // rows 3 and 9 where they are: address 0 all frame
        CHECK(shows(screen, 0, 0, ega(0)));
        CHECK(shows(screen, 0, 9 * 16, ega(63)));      // below scanline 100 too
        screen.scan_out();
        CHECK(shows(screen, 0, 0, ega(63)));           // the new start address
        CHECK(shows(screen, 0, 6 * 16, ega(63)));
    }

    TEST_CASE("a hook that removes itself runs to its end; none runs after it") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0B});
        std::vector <int> called;
        // What the hook keeps lives on the heap with it: read after it removed itself.
        const std::vector <std::uint8_t> red = {255, 0, 0};
        screen.on_horizontal_retrace([&called, red](text_mode_canvas& s, int scanline) {
            if (scanline == 100) {
                s.on_horizontal_retrace({});
            }
            s.set_palette_color(59, neutrino::color(red[0], red[1], red[2]));
            called.push_back(scanline);
        });
        screen.scan_out();
        REQUIRE(called.size() == 101);
        CHECK(called.back() == 100);
        CHECK(shows(screen, 0, 399, neutrino::color(255, 0, 0)));
        called.clear();
        screen.scan_out();
        CHECK(called.empty());
    }

    TEST_CASE("pel panning moves the screen left, the pixels coming in from the next cell of memory") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(1, 0) = text_cell{full_block, 0x0F};
        screen.cell(0, 1) = text_cell{full_block, 0x0F};    // the cell after row 0's last
        screen.set_pel_panning(3);
        screen.scan_out();
        CHECK(shows(screen, 4, 0, ega(0)));
        CHECK(shows(screen, 5, 0, ega(63)));
        CHECK(shows(screen, 12, 0, ega(63)));
        CHECK(shows(screen, 13, 0, ega(0)));
        CHECK(shows(screen, 636, 0, ega(0)));
        CHECK(shows(screen, 637, 0, ega(63)));
        CHECK(shows(screen, 639, 0, ega(63)));
    }

    TEST_CASE("after the line compare scanline the screen starts over from address 0, to the frame's end") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        // A diagonal: glyph row r lights pixel r mod 8, so a scanline tells which row it shows.
        std::array <std::uint8_t, 16> diagonal{};
        for (std::size_t r = 0; r < diagonal.size(); ++r) {
            diagonal[r] = static_cast <std::uint8_t>(0x80u >> (r % 8));
        }
        screen.set_glyph(1, diagonal);
        screen.cell(0, 0) = text_cell{1, 0x0F};              // shown below the split
        screen.cell(0, 4) = text_cell{full_block, 0x0F};     // the split's fifth row
        screen.cell(1, 5) = text_cell{full_block, 0x0E};     // the top's first row
        screen.cell(0, 17) = text_cell{full_block, 0x0E};    // the top's row 12, cut by the split
        screen.set_start_address(5 * text_mode_canvas::columns);
        screen.set_line_compare(195);                         // the split from 196: row 12, glyph row 4
        screen.set_pel_panning(2);
        screen.set_pixel_panning_mode(demoscene::pixel_panning_mode::above_split);
        screen.set_cursor_visible(false);                     // it would light address 0's rows 13-14
        // Raising the line compare once the split has begun does not end it.
        screen.on_horizontal_retrace([](text_mode_canvas& s, int scanline) {
            if (scanline == 250) {
                s.set_line_compare(1023);
            }
        });
        screen.scan_out();
        CHECK(shows(screen, 6, 0, ega(62)));      // panned by 2
        CHECK(shows(screen, 5, 0, ega(0)));
        CHECK(shows(screen, 13, 0, ega(62)));
        CHECK(shows(screen, 14, 0, ega(0)));
        CHECK(shows(screen, 0, 195, ega(62)));    // the line compare scanline is still the top's
        for (int r = 0; r < 16; ++r) {            // address 0 from its glyph's first row, not panned
            for (int x = 0; x < 16; ++x) {
                CAPTURE(r);
                CAPTURE(x);
                CHECK(shows(screen, x, 196 + r, x == r % 8 ? ega(63) : ega(0)));
            }
        }
        CHECK(shows(screen, 0, 196 + 4 * 16, ega(63)));   // past scanline 250, still the split
        CHECK(shows(screen, 7, 196 + 5 * 16 - 1, ega(63)));
        CHECK(shows(screen, 0, 196 + 5 * 16, ega(0)));
    }

    TEST_CASE("the split screen pans with the rest unless the pixel panning mode keeps it still") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(1, 0) = text_cell{full_block, 0x0F};
        screen.set_line_compare(199);
        screen.set_pel_panning(3);
        screen.scan_out();                        // as the BIOS leaves it: the whole screen pans
        CHECK(shows(screen, 4, 200, ega(0)));
        CHECK(shows(screen, 5, 200, ega(63)));
        CHECK(shows(screen, 12, 200, ega(63)));
        CHECK(shows(screen, 13, 200, ega(0)));
        screen.set_pixel_panning_mode(demoscene::pixel_panning_mode::above_split);
        screen.scan_out();
        CHECK(shows(screen, 7, 200, ega(0)));
        CHECK(shows(screen, 8, 200, ega(63)));
        CHECK(shows(screen, 15, 200, ega(63)));
        CHECK(shows(screen, 16, 200, ega(0)));
        CHECK(shows(screen, 5, 0, ega(63)));      // the top still pans
    }

    TEST_CASE("horizontal blanking run past the line's end blanks the next line's first columns, black") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0F});
        screen.set_palette_color(0, neutrino::color(200, 0, 0));    // the border: not what blanking shows
        screen.set_columns_shown(79);
        screen.scan_out();                        // the BIOS's 34 ends it in the same line
        CHECK(shows(screen, 0, 0, ega(63)));
        const auto blanked = [&screen](int value) {
            screen.set_end_horizontal_blanking(value);
            screen.scan_out();
            int columns = 0;
            while (columns < 80 && shows(screen, columns * 8, 399, neutrino::color(0, 0, 0))) {
                ++columns;
            }
            return columns;
        };
        CHECK(blanked(2) == 2);
        CHECK(shows(screen, 15, 0, neutrino::color(0, 0, 0)));
        CHECK(shows(screen, 16, 0, ega(63)));
        CHECK(shows(screen, 632, 0, neutrino::color(200, 0, 0)));
        CHECK(blanked(0) == 0);
        CHECK(blanked(16) == 16);
        CHECK(blanked(17) == 0);
        CHECK(blanked(35) == 0);
        CHECK(blanked(36) == 36);
        CHECK(blanked(63) == 63);
        screen.set_pel_panning(5);                // blanking is timing, not memory: panning keeps it
        CHECK(blanked(2) == 2);
    }

    TEST_CASE("the cursor lights its rows of the cell at its location in the foreground, blinking") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(10, 2) = text_cell{' ', 0x1E};           // yellow on blue
        screen.set_cursor_location(2 * text_mode_canvas::columns + 10);
        const int x = 10 * 8;
        const int y = 2 * 16;
        const auto lit_rows = [&] {
            screen.scan_out();
            std::vector <int> rows;
            for (int r = 0; r < 16; ++r) {
                if (shows(screen, x, y + r, ega(62))) {
                    CHECK(shows(screen, x + 7, y + r, ega(62)));
                    rows.push_back(r);
                } else {
                    CHECK(shows(screen, x, y + r, ega(1)));
                }
            }
            return rows;
        };
        CHECK(lit_rows() == std::vector <int>{13, 14});       // the mode's underline
        CHECK(shows(screen, x - 1, y + 13, ega(0)));
        CHECK(shows(screen, x + 8, y + 13, ega(0)));
        for (int i = 0; i < 8; ++i) {
            screen.vertical_retrace();
        }
        CHECK(lit_rows().empty());                            // hidden for 8 retraces
        for (int i = 0; i < 7; ++i) {
            screen.vertical_retrace();
        }
        CHECK(lit_rows().empty());
        screen.vertical_retrace();
        CHECK(lit_rows() == std::vector <int>{13, 14});       // shown for the next 8
        screen.set_cursor_start(0);
        screen.set_cursor_end(15);
        CHECK(lit_rows().size() == 16);
        screen.set_cursor_start(9);
        screen.set_cursor_end(8);
        CHECK(lit_rows().empty());                            // start past end: none
        screen.set_cursor_start(4);
        screen.set_cursor_visible(false);
        CHECK(lit_rows().empty());
        screen.set_cursor_visible(true);
        CHECK(lit_rows() == std::vector <int>{4, 5, 6, 7, 8});
        // It moves with its cell's pixels.
        screen.set_pel_panning(3);
        screen.scan_out();
        CHECK(shows(screen, x - 4, y + 4, ega(0)));          // the cells beside it: grey on black
        CHECK(shows(screen, x - 3, y + 4, ega(62)));
        CHECK(shows(screen, x + 4, y + 4, ega(62)));
        CHECK(shows(screen, x + 5, y + 4, ega(0)));
        text_mode_canvas fifty = text_mode_canvas::create(text_mode::vga_80x50);
        fifty.scan_out();
        CHECK(shows(fifty, 0, 5, ega(0)));
        CHECK(shows(fifty, 0, 6, ega(7)));                    // grey: a fresh cell's foreground
        CHECK(shows(fifty, 7, 7, ega(7)));
        CHECK(shows(fifty, 8, 6, ega(0)));
    }

    TEST_CASE("past the columns shown is border, the colour of DAC entry 0") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0F});
        screen.set_columns_shown(79);
        screen.set_palette_color(0, neutrino::color(200, 0, 0));
        screen.scan_out();
        CHECK(shows(screen, 631, 0, ega(63)));
        CHECK(shows(screen, 632, 0, neutrino::color(200, 0, 0)));
        CHECK(shows(screen, 639, 399, neutrino::color(200, 0, 0)));
    }

    TEST_CASE("what the horizontal retrace hook sets shows from its scanline on") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0B});          // light cyan: DAC entry 59
        const neutrino::color red(255, 0, 0);
        std::vector <int> called;
        screen.on_horizontal_retrace([&](text_mode_canvas& s, int scanline) {
            called.push_back(scanline);
            s.set_palette_color(59, scanline < 100 ? ega(59) : red);
        });
        screen.scan_out();
        CHECK(called.size() == 400);
        CHECK(called.front() == 0);
        CHECK(called.back() == 399);
        CHECK(shows(screen, 0, 99, ega(59)));
        CHECK(shows(screen, 0, 100, red));
        screen.on_horizontal_retrace({});
        screen.set_palette_color(59, ega(59));
        screen.scan_out();
        CHECK(shows(screen, 0, 100, ega(59)));
    }

    TEST_CASE("a redefined character shows its new rows; the rest of its glyph is blank") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        const std::array <std::uint8_t, 2> rows = {0x00, 0x07};
        screen.set_glyph(128, rows);
        screen.cell(0, 0) = text_cell{128, 0x0F};
        screen.scan_out();
        CHECK(shows(screen, 4, 1, ega(0)));
        CHECK(shows(screen, 5, 1, ega(63)));
        CHECK(shows(screen, 7, 1, ega(63)));
        CHECK(shows(screen, 7, 0, ega(0)));
        CHECK(shows(screen, 0, 2, ega(0)));       // the ROM's Ç lights these
        CHECK(shows(screen, 1, 2, ega(0)));
        CHECK(shows(screen, 1, 0, ega(0)));
        const std::array <std::uint8_t, 9> too_many{};
        CHECK_THROWS_AS(screen.set_glyph(129, too_many), std::out_of_range);
    }

    TEST_CASE("a register, cell or pixel out of range throws") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        CHECK_THROWS_AS(screen.set_pel_panning(8), std::out_of_range);
        CHECK_THROWS_AS(screen.set_pel_panning(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_columns_shown(81), std::out_of_range);
        CHECK_THROWS_AS(screen.set_start_address(text_mode_canvas::memory_size), std::out_of_range);
        CHECK_THROWS_AS(screen.set_line_compare(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_line_compare(1024), std::out_of_range);
        CHECK_THROWS_AS(screen.set_end_horizontal_blanking(64), std::out_of_range);
        CHECK_THROWS_AS(screen.set_end_horizontal_blanking(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_cursor_location(text_mode_canvas::memory_size), std::out_of_range);
        CHECK_THROWS_AS(screen.set_cursor_start(32), std::out_of_range);
        CHECK_THROWS_AS(screen.set_cursor_end(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_attribute_palette(16, 0), std::out_of_range);
        CHECK_THROWS_AS(screen.set_palette_color(256, neutrino::color(0, 0, 0)), std::out_of_range);
        CHECK_THROWS_AS((void) screen.cell(80, 0), std::out_of_range);
        // 16384 cells: row 204 ends at column 63.
        CHECK_NOTHROW((void) screen.cell(63, 204));
        CHECK_THROWS_AS((void) screen.cell(64, 204), std::out_of_range);
        CHECK_THROWS_AS((void) screen.cell(0, 205), std::out_of_range);
        CHECK_THROWS_AS((void) screen.get_palette_color(256), std::out_of_range);
        CHECK_THROWS_AS((void) screen.get_palette_color(-1), std::out_of_range);
        CHECK_NOTHROW(screen.set_line_compare(1023));
        // Off the screen is transparent black, as on a canvas.
        screen.scan_out();
        CHECK(screen.get_pixel(640, 0) == neutrino::color(0, 0, 0, 0));
        CHECK(screen.get_pixel(0, -1) == neutrino::color(0, 0, 0, 0));
        // Text written on the last row stops where memory does.
        screen.write(0, 204, std::string(80, 'x'), 0x07);
        CHECK(screen.cell(63, 204).character == 'x');
        CHECK(screen.cell(0, 0).character == ' ');
    }

    TEST_CASE("the DAC and attribute palette start as the BIOS loads them") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        for (int i = 0; i < 64; ++i) {
            CAPTURE(i);
            CHECK(screen.get_palette_color(i) == ega(i));
        }
        CHECK(screen.get_palette_color(64) == neutrino::color(0, 0, 0));
        screen.set_palette_color(200, neutrino::color(1, 2, 3));
        CHECK(screen.get_palette_color(200) == neutrino::color(1, 2, 3));
        // Attribute colour 6 is brown: DAC entry 20; 8 to 15 are entries 56 to 63.
        screen.clear(text_cell{full_block, 0x06});
        screen.cell(0, 0) = text_cell{full_block, 0x08};
        screen.scan_out();
        CHECK(shows(screen, 8, 0, ega(20)));
        CHECK(shows(screen, 0, 0, ega(56)));
        screen.set_attribute_palette(6, 200);
        screen.scan_out();
        CHECK(shows(screen, 8, 0, neutrino::color(1, 2, 3)));
    }

    TEST_CASE("a text screen's row is its 80 cells of memory, wholly in memory") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.clear(text_cell{'.', 0x07});
        for (int column = 0; column < text_mode_canvas::columns; ++column) {
            screen.cell(column, 3).character = static_cast <std::uint8_t>(column);
        }
        const std::span <text_cell> row = screen.row(3);
        CHECK(row.size() == 80);
        CHECK(row.data() == &screen.cell(0, 3));
        row[0].character = 'a';
        row[79].character = 'z';
        CHECK(screen.cell(0, 3).character == 'a');
        CHECK(screen.cell(79, 3).character == 'z');
        CHECK(screen.cell(1, 3).character == 1);
        CHECK(screen.cell(79, 2).character == '.');        // the cells either side keep theirs
        CHECK(screen.cell(0, 4).character == '.');
        constexpr int last = text_mode_canvas::memory_size / text_mode_canvas::columns - 1;
        CHECK(screen.row(last).size() == 80);                                  // row 203
        CHECK_THROWS_AS(static_cast <void>(screen.row(last + 1)), std::out_of_range);   // partly in memory
        CHECK_THROWS_AS(static_cast <void>(screen.row(-1)), std::out_of_range);
    }
}
