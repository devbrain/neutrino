//
// The text-mode scrollers' base: its retraces, its restart and keys, the cursor's blink, and its
// text.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <effects/text_mode/retrace_scroller.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>
#include <text_mode_canvas.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

using demoscene::text_mode;
using demoscene::text_mode_canvas;

// A scroller that tells what its base does with it.
class probe_scroller final : public demoscene::retrace_scroller {
public:
    probe_scroller() { start(); }

    using retrace_scroller::new_screen;
    using retrace_scroller::next_char;
    using retrace_scroller::screen;
    using retrace_scroller::shift_left;

    std::vector <std::string> log;

    [[nodiscard]] std::ptrdiff_t retraces() const { return std::count(log.begin(), log.end(), "retrace"); }

private:
    void start() override {
        new_screen(text_mode::vga_80x25);
        log.emplace_back("start");
    }
    void retrace() override { log.emplace_back("retrace"); }
    void keys(const neutrino::input_snapshot& in) override {
        log.emplace_back(in.pressed(neutrino::key::c) ? "keys c" : "keys");
    }
};

} // namespace

TEST_SUITE("demoscene::lib::retrace_scroller") {
    TEST_CASE("70 retraces a second, the fraction kept for the next frame; a long frame catches up 8 at most") {
        launcher_run run({});                   // the screen needs the fonts
        probe_scroller scroller;
        step(scroller, 0.1f);                   // 0.1 s: 7 retraces exactly
        CHECK(scroller.retraces() == 7);
        step(scroller, 0.05f);                  // 3.5: 3, and half a retrace owed
        CHECK(scroller.retraces() == 10);
        step(scroller, 0.05f);                  // 4
        CHECK(scroller.retraces() == 14);
        step(scroller, 1.0f);                   // 70 owed: 8
        CHECK(scroller.retraces() == 22);
        step(scroller, 0.0f);                   // the rest is not owed later
        CHECK(scroller.retraces() == 22);
    }

    TEST_CASE("R starts the scroller again; then its keys; then the frame's retraces") {
        launcher_run run({});
        probe_scroller scroller;
        scroller.log.clear();
        step(scroller, 0.1f, neutrino::key::r);
        const std::vector <std::string> retraces(7, "retrace");
        std::vector <std::string> expected{"start", "keys"};
        expected.insert(expected.end(), retraces.begin(), retraces.end());
        CHECK(scroller.log == expected);
        scroller.log.clear();
        step(scroller, 0.1f, neutrino::key::c);
        expected = {"keys c"};
        expected.insert(expected.end(), retraces.begin(), retraces.end());
        CHECK(scroller.log == expected);
    }

    TEST_CASE("each retrace is a vertical retrace of the screen: the cursor blinks 8 on, 8 off") {
        launcher_run run({});
        probe_scroller scroller;                // 80x25: the cursor on rows 13-14 of cell 0, light grey
        const auto cursor_lit = [&scroller] {
            scroller.screen().scan_out();
            return shows(scroller.screen(), 0, 13, ega(7));
        };
        CHECK(cursor_lit());
        step(scroller, 0.1f);                   // 7 retraces: on
        CHECK(cursor_lit());
        step(scroller, 0.05f);                  // 10: off
        CHECK_FALSE(cursor_lit());
        step(scroller, 0.05f);                  // 14: off
        CHECK_FALSE(cursor_lit());
        step(scroller, 0.05f);                  // 17: on
        CHECK(cursor_lit());
    }

    TEST_CASE("next_char goes around the text; a new screen reads it from its start") {
        launcher_run run({});
        probe_scroller scroller;
        std::string read;
        for (int i = 0; i < 5; ++i) {
            read += static_cast <char>(scroller.next_char("abc"));
        }
        CHECK(read == "abcab");
        scroller.new_screen(text_mode::vga_80x50);
        CHECK(scroller.next_char("abc") == 'a');
    }

    TEST_CASE("shift_left moves one row's cells left; its last cells keep theirs") {
        launcher_run run({});
        probe_scroller scroller;
        text_mode_canvas& screen = scroller.screen();
        for (int row = 2; row <= 4; ++row) {
            for (int column = 0; column < text_mode_canvas::columns; ++column) {
                screen.cell(column, row).character = static_cast <std::uint8_t>(column);
            }
        }
        scroller.shift_left(3, 2);
        for (int column = 0; column < text_mode_canvas::columns; ++column) {
            CAPTURE(column);
            CHECK(screen.cell(column, 3).character == (column < 78 ? column + 2 : column));
            CHECK(screen.cell(column, 2).character == column);
            CHECK(screen.cell(column, 4).character == column);
        }
    }
}
