//
// Bas van Gaalen's u_vga unit: its polygon fills and lines, against what the unit did.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include <bas_3d.hh>

namespace {

/// The pixels of @p screen, @p width a row, in colour @p c, as (x, y), row by row.
std::vector <std::pair <int, int>> pixels_of(std::span <const std::uint8_t> screen, int width, std::uint8_t c) {
    std::vector <std::pair <int, int>> found;
    for (std::size_t i = 0; i < screen.size(); ++i) {
        if (screen[i] == c) {
            found.emplace_back(static_cast <int>(i) % width, static_cast <int>(i) / width);
        }
    }
    return found;
}

/// The pixels of @p screen in colour @p c, and the box they fill: x0, y0, x1, y1 inclusive.
struct painted {
    std::size_t count = 0;
    int x0 = 320, y0 = 200, x1 = -1, y1 = -1;
};

painted paint(const std::vector <std::uint8_t>& screen, std::uint8_t c) {
    painted p;
    for (const auto& [x, y] : pixels_of(screen, 320, c)) {
        ++p.count;
        p.x0 = std::min(p.x0, x);
        p.y0 = std::min(p.y0, y);
        p.x1 = std::max(p.x1, x);
        p.y1 = std::max(p.y1, y);
    }
    return p;
}

} // namespace

TEST_SUITE("demoscene::lib::bas_3d") {
    TEST_CASE("u_vga's polygon fills from one left of a row's ends, rows 1 to 199 and ends 1 to 319") {
        std::vector <std::uint8_t> screen(320 * 200, 0);
        demoscene::bas_3d::polygon(screen, 10, 10, 20, 10, 20, 20, 10, 20, 0, 0, 5);
        const painted square = paint(screen, 5);
        CHECK(square.count == 11 * 12);
        CHECK(square.x0 == 9);
        CHECK(square.x1 == 20);
        CHECK(square.y0 == 10);
        CHECK(square.y1 == 20);
        demoscene::bas_3d::polygon(screen, 10, 10, 20, 10, 20, 20, 10, 20, 100, 50, 6);
        const painted moved = paint(screen, 6);
        CHECK(moved.count == 11 * 12);
        CHECK(moved.x0 == 109);
        CHECK(moved.y0 == 60);
        demoscene::bas_3d::polygon(screen, -10, -10, 5, -10, 5, 5, -10, 5, 0, 0, 7);
        const painted top_left = paint(screen, 7);
        CHECK(top_left.count == 5 * 6);         // rows 1 to 5, columns 0 to 5
        CHECK(top_left.x0 == 0);
        CHECK(top_left.y0 == 1);
        demoscene::bas_3d::polygon(screen, 310, 190, 330, 190, 330, 210, 310, 210, 0, 0, 8);
        const painted bottom_right = paint(screen, 8);
        CHECK(bottom_right.count == 10 * 11);   // rows 190 to 199, columns 309 to 319
        CHECK(bottom_right.x1 == 319);
        CHECK(bottom_right.y1 == 199);
        demoscene::bas_3d::polygon(screen, 10, 200, 20, 200, 20, 220, 10, 220, 0, 0, 9);
        demoscene::bas_3d::polygon(screen, 10, -20, 20, -20, 20, 0, 10, 0, 0, 0, 9);
        CHECK(paint(screen, 9).count == 0);     // below the screen, and on row 0 at most
        // Edges across a row set its first end only: a quadrilateral flat on one row leaves it unfilled
        demoscene::bas_3d::polygon(screen, 10, 50, 20, 50, 30, 50, 40, 50, 0, 0, 10);
        CHECK(paint(screen, 10).count == 0);
    }

    TEST_CASE("u_vga's vga_line steps as the unit does: a steep line one row past its end") {
        using pixels = std::vector <std::pair <int, int>>;
        const auto line = [](int x1, int y1, int x2, int y2) {
            std::vector <std::uint8_t> screen(64000, 0);
            demoscene::bas_3d::vga_line(screen, x1, y1, x2, y2, 5);
            return pixels_of(screen, 320, 5);
        };
        CHECK(line(10, 10, 12, 14) == pixels{{10, 10}, {10, 11}, {10, 12}, {11, 13}, {12, 14}, {12, 15}});
        CHECK(line(12, 14, 10, 10) == pixels{{10, 10}, {10, 11}, {10, 12}, {11, 13}, {12, 14}, {12, 15}});
        CHECK(line(10, 10, 14, 12) == pixels{{10, 10}, {11, 10}, {12, 11}, {13, 12}, {14, 12}});
        CHECK(line(14, 10, 10, 12) == pixels{{13, 10}, {14, 10}, {12, 11}, {10, 12}, {11, 12}});
        CHECK(line(20, 30, 16, 30) == pixels{{16, 30}, {17, 30}, {18, 30}, {19, 30}, {20, 30}});
        CHECK(line(7, 50, 7, 47) == pixels{{7, 47}, {7, 48}, {7, 49}, {7, 50}});
        CHECK(line(318, 5, 322, 5) == pixels{{318, 5}, {319, 5}, {0, 6}, {1, 6}, {2, 6}});    // past the edge
        CHECK(line(10, 199, 10, 203) == pixels{{10, 199}});                                  // past the end
    }
}
