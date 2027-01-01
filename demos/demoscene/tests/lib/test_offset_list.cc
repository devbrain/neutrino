//
// The offset list Bas's hardware stretcher writes in the horizontal retrace.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <neutrino/video/color.hh>
#include <screen/display.hh>
#include <screen/offset_list.hh>
#include <screen/screen.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// The memory row each picture row of @p screen shows, its rows filled 1 + y: 200 past memory.
std::vector <int> rows_shown(launcher_run& run, demoscene::screen& screen) {
    const std::vector <neutrino::color> px = screen_shot(run, screen, {320, 200});
    std::vector <int> rows;
    for (int y = 0; y < 200; ++y) {
        const neutrino::color c = px[static_cast <std::size_t>(y) * 320];
        int row = 0;
        while (row < 200 && !same_rgb(c, screen.get_palette_color(1 + row))) {
            ++row;
        }
        rows.push_back(row);
    }
    return rows;
}

std::vector <int> rows_up_to(int last) {
    std::vector <int> rows(200);
    for (int y = 0; y < 200; ++y) {
        rows[static_cast <std::size_t>(y)] = std::min(y, last);
    }
    return rows;
}

} // namespace

TEST_SUITE("demoscene::lib::offset_list") {
    TEST_CASE("line s is the offset from scanline s on, the last line's to the end; it goes with its hook") {
        launcher_run run({});                   // the screen's canvas needs the application
        demoscene::screen screen = demoscene::screen::create(demoscene::mode_13h);
        for (int i = 1; i <= 200; ++i) {
            screen.set_palette_color(i, demoscene::dac_color(i & 63, i >> 6, 0));
        }
        for (int y = 0; y < 200; ++y) {
            std::ranges::fill(screen.row(y), static_cast <std::uint8_t>(1 + y));
        }
        std::optional <demoscene::offset_list> offsets;
        offsets.emplace(screen, 400);
        CHECK(offsets->lines().size() == 400);
        CHECK(rows_shown(run, screen) == rows_up_to(199));          // each line the width
        std::fill(offsets->lines().begin() + 5, offsets->lines().end(), 0);
        CHECK(rows_shown(run, screen) == rows_up_to(2));            // rows at scanlines 2 and 4
        offsets->resize(3);                  // the last line, the width, to the end
        CHECK(rows_shown(run, screen) == rows_up_to(199));
        offsets->resize(5);
        CHECK(offsets->lines()[4] == 320);
        offsets->lines()[2] = 0;
        offsets->lines()[3] = 0;
        offsets->lines()[4] = 0;             // a row's start at scanline 2 counts line 2's
        CHECK(rows_shown(run, screen) == rows_up_to(0));
        offsets->resize(0);                  // no lines: the offset as the last line left it
        CHECK(rows_shown(run, screen) == rows_up_to(0));
        // the list goes, its lines last 0, its storage kept: a hook left behind would go on
        // reading what it left
        offsets->resize(400);
        std::ranges::fill(offsets->lines(), 0);
        offsets.reset();
        screen.set_offset(320);
        CHECK(rows_shown(run, screen) == rows_up_to(199));              // no hook left
    }
}
