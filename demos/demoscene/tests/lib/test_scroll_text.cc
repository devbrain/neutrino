//
// How the scrollers walk their text and the glyph coming in, and feed its column in at the
// screen's edge.
//
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include <screen/screen.hh>
#include <text/rom_glyphs.hh>
#include <text/scroll_text.hh>
#include <text/text_mode_canvas.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

    using demoscene::glyph_cursor;
    using demoscene::last_character;
    using demoscene::rom_glyphs;
    using demoscene::scroll_text;
    using demoscene::text_cell;
    using demoscene::text_mode_canvas;

    std::string read(scroll_text& text, int n) {
        std::string out;
        for (int i = 0; i < n; ++i) {
            out += static_cast <char>(text.next());
        }
        return out;
    }

} // namespace

TEST_SUITE("demoscene::lib::scroll_text") {
    TEST_CASE("a scroll text gives its characters round its end, or one short of it") {
        scroll_text shown("abc");
        CHECK(shown.position() == 0);
        CHECK(read(shown, 5) == "abcab");
        CHECK(shown.position() == 2);
        shown.restart();
        CHECK(shown.position() == 0);
        CHECK(shown.next() == 'a');
        CHECK(shown.position() == 1);

        scroll_text hidden("abc", last_character::hidden);
        CHECK(read(hidden, 5) == "ababa");
        CHECK(hidden.position() == 1);

        scroll_text byte("\xdb");
        CHECK(byte.next() == 0xdb);                     // a byte, not a char's sign
        CHECK(byte.position() == 0);

        CHECK_THROWS_AS(scroll_text(""), std::invalid_argument);
        CHECK_THROWS_AS(scroll_text("", last_character::hidden), std::invalid_argument);
        CHECK_THROWS_AS(scroll_text("a", last_character::hidden), std::invalid_argument);
        CHECK_NOTHROW(scroll_text("ab", last_character::hidden));
    }

    TEST_CASE("a glyph cursor holds each column some steps and says when the glyph is done") {
        glyph_cursor eight;
        std::vector <int> columns;
        std::vector <bool> done;
        for (int i = 0; i < 10; ++i) {
            columns.push_back(eight.column());
            done.push_back(eight.advance());
        }
        CHECK(columns == std::vector <int>{0, 1, 2, 3, 4, 5, 6, 7, 0, 1});
        CHECK(done == std::vector <bool>{false, false, false, false, false, false, false, true, false, false});

        glyph_cursor slow(3, 2);
        columns.clear();
        done.clear();
        for (int i = 0; i < 7; ++i) {
            columns.push_back(slow.column());
            done.push_back(slow.advance());
        }
        CHECK(columns == std::vector <int>{0, 0, 1, 1, 2, 2, 0});
        CHECK(done == std::vector <bool>{false, false, false, false, false, true, false});
        CHECK(slow.step() == 1);
        slow.restart();
        CHECK(slow.step() == 0);
        CHECK(slow.column() == 0);

        CHECK_THROWS_AS(glyph_cursor(0), std::invalid_argument);
        CHECK_THROWS_AS(glyph_cursor(8, 0), std::invalid_argument);
    }

    TEST_CASE("feed_column puts a glyph's column on a pixel column, a colour a row where it is lit") {
        launcher_run run({});                   // the canvas needs the application
        demoscene::screen s = demoscene::screen::create(demoscene::mode_13h);
        const rom_glyphs cga = rom_glyphs::of(neutrino::bios_font::cga_8x8);
        const std::array <std::uint8_t, 8> colors{11, 12, 13, 14, 15, 16, 17, 18};
        for (int y = 0; y < 10; ++y) {
            s.row(100 + y)[319] = 99;
        }
        demoscene::feed_column(s, 319, 101, cga, 'A', 2, colors);
        CHECK(s.row(100)[319] == 99);           // above and below the glyph: as they were
        CHECK(s.row(109)[319] == 99);
        for (int y = 0; y < 8; ++y) {
            CAPTURE(y);
            CHECK(s.row(101 + y)[319] == (cga.lit('A', y, 2) ? colors[static_cast <std::size_t>(y)] : 0));
        }
        CHECK(s.row(101 + 7)[319] == 0);        // 'A''s last row is blank
        CHECK(s.row(101)[319] == 11);           // its top row lights column 2
        CHECK(s.row(101)[318] == 0);            // the column beside: untouched
        CHECK_THROWS_AS(demoscene::feed_column(s, 320, 0, cga, 'A', 0, colors), std::out_of_range);
        CHECK_THROWS_AS(demoscene::feed_column(s, -1, 0, cga, 'A', 0, colors), std::out_of_range);
        s.row(193)[0] = 99;
        CHECK_THROWS_AS(demoscene::feed_column(s, 0, 193, cga, 'A', 0, colors), std::out_of_range);
        CHECK(s.row(193)[0] == 99);             // nothing written: the glyph's last row is off the screen
        CHECK_THROWS_AS(demoscene::feed_column(s, 0, -1, cga, 'A', 0, colors), std::out_of_range);
        const std::array <std::uint8_t, 7> short_colors{};
        CHECK_THROWS_AS(demoscene::feed_column(s, 0, 0, cga, 'A', 0, short_colors), std::invalid_argument);
    }

    TEST_CASE("feed_cells puts a glyph's column in the last column of cells, each pixel some rows tall") {
        launcher_run run({});                   // the screen's canvas needs the application
        text_mode_canvas screen = text_mode_canvas::create(demoscene::text_mode::vga_80x50);
        const rom_glyphs cga = rom_glyphs::of(neutrino::bios_font::cga_8x8);
        const text_cell lit{0xDB, 0x1F};
        const text_cell unlit{' ', 0x10};
        screen.cell(79, 2) = text_cell{'x', 0x07};
        screen.cell(79, 19) = text_cell{'y', 0x07};
        demoscene::feed_cells(screen, 3, 2, cga, 'A', 3, lit, unlit);
        CHECK(screen.cell(79, 2) == text_cell{'x', 0x07});
        CHECK(screen.cell(79, 19) == text_cell{'y', 0x07});
        for (int y = 0; y < 8; ++y) {
            CAPTURE(y);
            const text_cell expected = cga.lit('A', y, 3) ? lit : unlit;
            CHECK(screen.cell(79, 3 + 2 * y) == expected);
            CHECK(screen.cell(79, 4 + 2 * y) == expected);
            CHECK(screen.cell(78, 3 + 2 * y) == text_cell{});
        }
        CHECK(screen.cell(79, 3) == lit);       // 'A''s top row lights column 3
        CHECK(screen.cell(79, 17) == unlit);    // its last row is blank
        CHECK_THROWS_AS(demoscene::feed_cells(screen, 204, 1, cga, 'A', 0, lit, unlit), std::out_of_range);
        // 16384 cells hold 204 rows and 64 cells: rows 197 to 204 are not all in memory
        screen.cell(79, 197) = text_cell{'z', 0x07};
        CHECK_THROWS_AS(demoscene::feed_cells(screen, 197, 1, cga, 'A', 0, lit, unlit), std::out_of_range);
        CHECK(screen.cell(79, 197) == text_cell{'z', 0x07});
        CHECK_NOTHROW(demoscene::feed_cells(screen, 196, 1, cga, 'A', 0, lit, unlit));
        CHECK_THROWS_AS(demoscene::feed_cells(screen, 0, 0, cga, 'A', 0, lit, unlit), std::invalid_argument);
    }
}
