//
// Bas van Gaalen's u_3d and u_vga units: their sine tables, turns, projections and sorts, and their
// polygon fills and lines, against what the units did.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include <bas_3d.hh>

namespace {

/// A frame's corners and sorted faces as 3D_FCUBE had them: its x, y and z angles, the corners on
/// the screen with their depths, and the faces' depths and numbers far to near, from 0.
struct fcube_geometry {
    std::uint8_t phix, phiy, phiz;
    std::array <int, 8> xp, yp, z;
    std::array <int, 6> polyz, pind;
};

// Frames 1, 77 and 200 of the DOSBox run
constexpr std::array <fcube_geometry, 3> fcube_geometries{{
    {0, 0, 0, {178, 182, 138, 142, 178, 182, 138, 142}, {118, 122, 122, 118, 82, 78, 78, 82},
     {-20, 20, 20, -20, -20, 20, 20, -20}, {-20, 0, 0, 0, 0, 20}, {1, 3, 4, 0, 2, 5}},
    {152, 228, 104, {126, 149, 173, 150, 149, 167, 193, 172}, {100, 125, 129, 99, 75, 100, 100, 71},
     {2, -14, 16, 32, -16, -32, -2, 14}, {-15, -9, -8, 8, 9, 15}, {0, 3, 5, 1, 2, 4}},
    {142, 85, 114, {179, 145, 129, 160, 192, 160, 144, 171}, {124, 107, 109, 125, 90, 70, 79, 95},
     {15, 30, -3, -18, 3, 18, -15, -30}, {-16, -7, -6, 6, 7, 16}, {4, 1, 3, 2, 5, 0}},
}};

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
    TEST_CASE("the u_3d unit's tables are its negated cosine and sine") {
        constexpr std::array <std::size_t, 8> at{0, 1, 32, 64, 96, 128, 192, 255};
        constexpr std::array <int, 8> cosines{-128, -128, -91, 0, 91, 128, 0, -128};
        constexpr std::array <int, 8> sines{0, -3, -91, -128, -91, 0, 128, 3};
        for (std::size_t i = 0; i < at.size(); ++i) {
            CAPTURE(at[i]);
            CHECK(demoscene::bas_3d::ctab()[at[i]] == cosines[i]);
            CHECK(demoscene::bas_3d::stab()[at[i]] == sines[i]);
        }
    }

    TEST_CASE("the u_3d unit turns, projects and sorts 3D_FCUBE's corners and faces as the unit did") {
        constexpr std::array <std::array <int, 3>, 8> points{{
            {-20, -20, -20}, {-20, -20, 20}, {20, -20, 20}, {20, -20, -20},
            {-20, 20, -20}, {-20, 20, 20}, {20, 20, 20}, {20, 20, -20}}};
        constexpr std::array <std::array <std::size_t, 4>, 6> planes{{
            {0, 4, 5, 1}, {0, 3, 7, 4}, {0, 1, 2, 3}, {4, 5, 6, 7}, {7, 6, 2, 3}, {1, 2, 6, 5}}};
        for (const fcube_geometry& g : fcube_geometries) {
            CAPTURE(static_cast <int>(g.phix));
            std::array <int, 8> z{};
            for (std::size_t n = 0; n < points.size(); ++n) {
                CAPTURE(n);
                int x = points[n][0];
                int y = points[n][1];
                z[n] = points[n][2];
                demoscene::bas_3d::rotate(x, y, z[n], g.phix, g.phiy, g.phiz);
                int xp = 0;
                int yp = 0;
                demoscene::bas_3d::conv3dto2d(xp, yp, x, y, z[n]);
                CHECK(xp + 160 == g.xp[n]);
                CHECK(yp + 100 == g.yp[n]);
                CHECK(z[n] == g.z[n]);
            }
            std::array <int, 6> polyz{};
            std::array <int, 6> pind{};
            for (std::size_t n = 0; n < planes.size(); ++n) {
                polyz[n] = (z[planes[n][0]] + z[planes[n][1]] + z[planes[n][2]] + z[planes[n][3]]) / 4;
                pind[n] = static_cast <int>(n);
            }
            demoscene::bas_3d::quicksort(polyz, pind);
            CHECK(polyz == g.polyz);
            CHECK(pind == g.pind);
        }
        // Equal depths, in the order the unit's quicksort leaves them (run in DOSBox): the middle pivot's
        constexpr std::array <std::array <int, 6>, 3> tied{{
            {1, 1, 2, 1, 1, 2}, {2, 1, 1, 2, 1, 1}, {1, 2, 1, 1, 2, 1}}};
        constexpr std::array <std::array <int, 6>, 3> tied_order{{
            {4, 3, 0, 1, 5, 2}, {4, 5, 2, 1, 0, 3}, {3, 5, 2, 0, 4, 1}}};
        for (std::size_t t = 0; t < tied.size(); ++t) {
            CAPTURE(t);
            std::array <int, 6> polyz = tied[t];
            std::array <int, 6> pind{0, 1, 2, 3, 4, 5};
            demoscene::bas_3d::quicksort(polyz, pind);
            CHECK(pind == tied_order[t]);
        }
        int x = 0;
        int y = 0;
        demoscene::bas_3d::conv3dto2d(x, y, 5, 5, demoscene::bas_3d::dist);
        CHECK(x == -1);
        CHECK(y == -1);
    }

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

    TEST_CASE("u_3d's checkfront is the sign of the turn in Pascal's 16 bits") {
        CHECK(demoscene::bas_3d::checkfront(0, 0, 0, 10, 10, 0));
        CHECK_FALSE(demoscene::bas_3d::checkfront(0, 0, 10, 0, 0, 10));
        CHECK_FALSE(demoscene::bas_3d::checkfront(0, 0, 10, 10, 20, 20));      // a line: 0
        CHECK(demoscene::bas_3d::checkfront(0, 0, 200, 0, 0, 200));            // -40000, 25536 in 16 bits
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
