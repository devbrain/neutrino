//
// What the text-mode scrollers do to their screen and their text: a row's cells moved left, and
// the text read round its end.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

#include <effects/text_mode/text_scrolling.hh>
#include <text/text_mode_canvas.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

using demoscene::text_mode;
using demoscene::text_mode_canvas;

} // namespace

TEST_SUITE("demoscene::lib::text_scrolling") {
    TEST_CASE("next_char reads the text from where it is, round its end") {
        std::size_t at = 0;
        std::string read;
        for (int i = 0; i < 5; ++i) {
            read += static_cast <char>(demoscene::next_char("abc", at));
        }
        CHECK(read == "abcab");
        CHECK(at == 2);
        at = 0;
        CHECK(demoscene::next_char("abc", at) == 'a');
        CHECK(at == 1);
        at = 0;
        CHECK(demoscene::next_char("\xdb", at) == 0xdb);      // a byte, not a char's sign
        CHECK(at == 0);
        CHECK_THROWS_AS(static_cast <void>(demoscene::next_char("", at)), std::invalid_argument);
        at = 3;
        CHECK_THROWS_AS(static_cast <void>(demoscene::next_char("abc", at)), std::out_of_range);
    }

    TEST_CASE("shift_left moves one row's cells left; its last cells keep theirs") {
        launcher_run run({});                   // the screen needs the fonts
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        for (int row = 2; row <= 4; ++row) {
            for (int column = 0; column < text_mode_canvas::columns; ++column) {
                screen.cell(column, row).character = static_cast <std::uint8_t>(column);
            }
        }
        demoscene::shift_left(screen, 3, 2);
        for (int column = 0; column < text_mode_canvas::columns; ++column) {
            CAPTURE(column);
            CHECK(screen.cell(column, 3).character == (column < 78 ? column + 2 : column));
            CHECK(screen.cell(column, 2).character == column);
            CHECK(screen.cell(column, 4).character == column);
        }
        demoscene::shift_left(screen, 4, 0);
        CHECK(screen.cell(0, 4).character == 0);
        demoscene::shift_left(screen, 4, text_mode_canvas::columns);
        CHECK(screen.cell(0, 4).character == 0);
        CHECK(screen.cell(79, 4).character == 79);
    }

    TEST_CASE("shift_left takes a row wholly in memory and 0 to a row's cells") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        constexpr int last = text_mode_canvas::memory_size / text_mode_canvas::columns - 1;   // 203
        demoscene::shift_left(screen, last, 1);
        CHECK_THROWS_AS(demoscene::shift_left(screen, last + 1, 1), std::out_of_range);     // partly in memory
        CHECK_THROWS_AS(demoscene::shift_left(screen, -1, 1), std::out_of_range);
        CHECK_THROWS_AS(demoscene::shift_left(screen, 0, -1), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::shift_left(screen, 0, text_mode_canvas::columns + 1), std::invalid_argument);
    }
}
