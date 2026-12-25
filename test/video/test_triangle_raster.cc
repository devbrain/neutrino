//
// Created by igor on 25/12/2026.
//
// The triangle rasterizer: the outline is the pixels nearest the edges, the fill the outline
// and all it encloses, each pixel once, whatever the order of the corners.

#include <doctest/doctest.h>

#include "video/painter/triangle_raster.hh"

#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <utility>
#include <vector>

using neutrino::rect;
using neutrino::detail::drawing::corner_pixel;
using neutrino::detail::drawing::pixel_run;
using neutrino::detail::drawing::triangle_part;
using neutrino::detail::drawing::triangle_runs;

namespace {
    using pixel = std::pair <int, int>; // x, y
    using corners = std::array <corner_pixel, 3>;

    const rect everywhere{-1000, -1000, 2000, 2000};

    std::vector <pixel_run> runs_of(const corners& c, triangle_part part, const rect& bounds = everywhere) {
        std::vector <pixel_run> out;
        triangle_runs(c, part, bounds, out);
        return out;
    }

    // The pixels of @p runs; false when two runs hold the same pixel.
    bool pixels_of(const std::vector <pixel_run>& runs, std::set <pixel>& out) {
        out.clear();
        for (const pixel_run& r : runs) {
            for (int x = r.first; x <= r.last; ++x) {
                if (!out.insert({x, r.y}).second) {
                    return false;
                }
            }
        }
        return true;
    }

    std::set <pixel> pixels(const corners& c, triangle_part part, const rect& bounds = everywhere) {
        std::set <pixel> out;
        REQUIRE(pixels_of(runs_of(c, part, bounds), out));
        return out;
    }

    // @p part drawn into a w × h picture: '#' a pixel, '.' none, a row per string.
    std::vector <std::string> picture(const corners& c, triangle_part part, int w, int h) {
        std::vector <std::string> rows(static_cast <std::size_t>(h), std::string(static_cast <std::size_t>(w), '.'));
        for (const auto& [x, y] : pixels(c, part)) {
            REQUIRE(x >= 0);
            REQUIRE(x < w);
            REQUIRE(y >= 0);
            REQUIRE(y < h);
            rows[static_cast <std::size_t>(y)][static_cast <std::size_t>(x)] = '#';
        }
        return rows;
    }

    // Twice the signed area of (a, b, p): which side of the line a -> b the point p is on.
    double side(corner_pixel a, corner_pixel b, double px, double py) {
        return (b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x);
    }

    // The centre of pixel (x, y) strictly inside the triangle whose corners are the centres of
    // the corner pixels (on the same grid, so the pixel centre is (x, y) itself).
    bool strictly_inside(const corners& c, int x, int y) {
        const double s0 = side(c[0], c[1], x, y);
        const double s1 = side(c[1], c[2], x, y);
        const double s2 = side(c[2], c[0], x, y);
        return (s0 > 0 && s1 > 0 && s2 > 0) || (s0 < 0 && s1 < 0 && s2 < 0);
    }
}

TEST_SUITE("neutrino::detail::drawing::triangle_runs") {
    TEST_CASE("the outline is the pixels nearest the edges; the fill is it and all it encloses") {
        const corners right_angle{{{0, 0}, {6, 0}, {0, 6}}};
        CHECK(picture(right_angle, triangle_part::outline, 7, 7) == std::vector <std::string>{
                  "#######",
                  "#....#.",
                  "#...#..",
                  "#..#...",
                  "#.#....",
                  "##.....",
                  "#......"});
        CHECK(picture(right_angle, triangle_part::fill, 7, 7) == std::vector <std::string>{
                  "#######",
                  "######.",
                  "#####..",
                  "####...",
                  "###....",
                  "##.....",
                  "#......"});
        // Closer to horizontal: a pixel in every column, a tie (column 2, half way) downwards.
        const corners shallow{{{0, 0}, {4, 1}, {4, 1}}};
        CHECK(picture(shallow, triangle_part::outline, 5, 2) == std::vector <std::string>{"##...", "..###"});
        // Closer to vertical: a pixel in every row, a tie (row 2, half way) to the right.
        const corners steep{{{0, 0}, {1, 4}, {1, 4}}};
        CHECK(picture(steep, triangle_part::outline, 2, 5) == std::vector <std::string>{"#.", "#.", ".#", ".#", ".#"});
        // So thin that on its middle row the long edge's pixels hold the short edges' (2..3 and
        // 3..4 inside 2..5): the fill reaches the end of the longest, as the outline does.
        const corners thin{{{0, 0}, {3, 1}, {7, 2}}};
        const std::vector <std::string> thin_picture{"##......", "..####..", ".....###"};
        CHECK(picture(thin, triangle_part::outline, 8, 3) == thin_picture);
        CHECK(picture(thin, triangle_part::fill, 8, 3) == thin_picture);
    }

    TEST_CASE("equal corners are one pixel; corners on one line are the line between the outer two") {
        CHECK(pixels(corners{{{3, 4}, {3, 4}, {3, 4}}}, triangle_part::outline) == std::set <pixel>{{3, 4}});
        CHECK(pixels(corners{{{3, 4}, {3, 4}, {3, 4}}}, triangle_part::fill) == std::set <pixel>{{3, 4}});
        const std::set <pixel> line = pixels(corners{{{0, 0}, {9, 3}, {9, 3}}}, triangle_part::outline);
        CHECK(pixels(corners{{{0, 0}, {6, 2}, {9, 3}}}, triangle_part::outline) == line);
        CHECK(pixels(corners{{{6, 2}, {0, 0}, {9, 3}}}, triangle_part::fill) == line);
        CHECK(pixels(corners{{{2, 1}, {5, 1}, {9, 1}}}, triangle_part::outline)
              == std::set <pixel>{{2, 1}, {3, 1}, {4, 1}, {5, 1}, {6, 1}, {7, 1}, {8, 1}, {9, 1}});
    }

    TEST_CASE("every triangle of a 5 x 5 grid: the fill holds the outline, each pixel once, in any corner order") {
        std::array <corner_pixel, 25> grid{};
        for (int i = 0; i < 25; ++i) {
            grid[static_cast <std::size_t>(i)] = {static_cast <double>(i % 5), static_cast <double>(i / 5)};
        }
        int checked = 0;
        for (const corner_pixel& a : grid) {
            for (const corner_pixel& b : grid) {
                for (const corner_pixel& c : grid) {
                    const corners t{{a, b, c}};
                    const auto outline_runs = runs_of(t, triangle_part::outline);
                    const auto fill_runs = runs_of(t, triangle_part::fill);
                    std::set <pixel> outline;
                    std::set <pixel> fill;
                    REQUIRE(pixels_of(outline_runs, outline));
                    REQUIRE(pixels_of(fill_runs, fill));
                    // Row by row from the top; the fill one run a row; the outline's runs apart.
                    for (std::size_t i = 1; i < fill_runs.size(); ++i) {
                        REQUIRE(fill_runs[i].y == fill_runs[i - 1].y + 1);
                    }
                    for (std::size_t i = 1; i < outline_runs.size(); ++i) {
                        const pixel_run& p = outline_runs[i - 1];
                        const pixel_run& r = outline_runs[i];
                        REQUIRE((r.y > p.y || (r.y == p.y && r.first > p.last + 1)));
                    }
                    REQUIRE(std::includes(fill.begin(), fill.end(), outline.begin(), outline.end()));
                    for (const corner_pixel& k : t) {
                        REQUIRE(outline.contains({static_cast <int>(k.x), static_cast <int>(k.y)}));
                    }
                    // Inside the edges: every pixel whose centre is strictly within the triangle
                    // is filled, and every filled pixel off the outline is one of those.
                    for (int y = 0; y < 5; ++y) {
                        for (int x = 0; x < 5; ++x) {
                            if (strictly_inside(t, x, y)) {
                                REQUIRE(fill.contains({x, y}));
                            }
                        }
                    }
                    for (const pixel& p : fill) {
                        if (!outline.contains(p)) {
                            REQUIRE(strictly_inside(t, p.first, p.second));
                        }
                    }
                    // The same pixels whatever the order of the corners.
                    for (const corners& o : {corners{{a, c, b}}, corners{{b, a, c}}, corners{{b, c, a}},
                                             corners{{c, a, b}}, corners{{c, b, a}}}) {
                        REQUIRE(pixels(o, triangle_part::outline) == outline);
                        REQUIRE(pixels(o, triangle_part::fill) == fill);
                    }
                    ++checked;
                }
            }
        }
        CHECK(checked == 25 * 25 * 25);
    }

    TEST_CASE("bounds keep the pixels within them, as if the rest were drawn and cut away") {
        const corners t{{{-7, -3}, {21, 5}, {4, 19}}};
        const rect bounds{2, 1, 9, 11};
        for (const triangle_part part : {triangle_part::outline, triangle_part::fill}) {
            std::set <pixel> expected;
            for (const pixel& p : pixels(t, part)) {
                if (p.first >= bounds.x && p.first < bounds.x + bounds.w && p.second >= bounds.y
                    && p.second < bounds.y + bounds.h) {
                    expected.insert(p);
                }
            }
            CHECK_FALSE(expected.empty());
            CHECK(pixels(t, part, bounds) == expected);
        }
        CHECK(runs_of(t, triangle_part::fill, rect{0, 0, 0, 5}).empty());
        CHECK(runs_of(t, triangle_part::fill, rect{100, 100, 5, 5}).empty());
    }

    TEST_CASE("a triangle moved by 2^24 pixels keeps its pixels, moved with it") {
        const corners t{{{3, 1}, {29, 9}, {11, 23}}};
        constexpr int by = 16777216; // 2^24, where a float stops holding every whole number
        const auto d = static_cast <double>(by);
        const corners moved{{{3 + d, 1 + d}, {29 + d, 9 + d}, {11 + d, 23 + d}}};
        for (const triangle_part part : {triangle_part::outline, triangle_part::fill}) {
            std::set <pixel> expected;
            for (const auto& [x, y] : pixels(t, part)) {
                expected.insert({x + by, y + by});
            }
            CHECK(pixels(moved, part, rect{by - 4, by - 4, 48, 48}) == expected);
        }
    }

    TEST_CASE("a corner far off the bounds costs only the rows in them, and keeps the pixels near") {
        const rect bounds{0, 0, 64, 48};
        // A corner 2^40 pixels away: the work is the 48 rows.
        const corners far{{{0, 0}, {1099511627776.0, 0}, {0, 40}}};
        const auto fill = runs_of(far, triangle_part::fill, bounds);
        REQUIRE(fill.size() == 41);
        // The long edge is so shallow it crosses the bounds as row 0; the slant edge leaves
        // the bounds' last column for every row it reaches.
        CHECK(fill.front().first == 0);
        CHECK(fill.front().last == 63);
        CHECK(fill.back().y == 40);
        CHECK(fill.back().last == 63);
        CHECK(runs_of(far, triangle_part::outline, bounds).size() >= 41);
        // Past 2^53 the coordinates are no longer exact, but the fill still holds the outline:
        // corners as far as a float reaches.
        const corners huge{{{-3.0e38, -3.0e38}, {3.0e38, 3}, {5, 3.0e38}}};
        std::set <pixel> outline;
        std::set <pixel> filled;
        REQUIRE(pixels_of(runs_of(huge, triangle_part::outline, bounds), outline));
        REQUIRE(pixels_of(runs_of(huge, triangle_part::fill, bounds), filled));
        CHECK(std::includes(filled.begin(), filled.end(), outline.begin(), outline.end()));
        for (const pixel& p : filled) {
            CHECK(p.first >= 0);
            CHECK(p.first < 64);
            CHECK(p.second >= 0);
            CHECK(p.second < 48);
        }
    }
}
