//
// Marius Ellen's quadrilateral fill in its three forms: the THREEDEE unit's clipped one, the
// unclipped one of 3DCUBESH and 3DHOLESH, and u_vga's polygon, against what the routines did.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include <raster/quad_filler.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// The columns of row @p y holding colour @p c, first and last, or -1 and -1 for none; they must
/// run unbroken.
std::pair <int, int> run_of(const std::vector <std::uint8_t>& screen, int y, std::uint8_t c) {
    const std::vector <int> xs = columns_in(screen, 320, y, c);
    const int first = xs.empty() ? -1 : xs.front();
    const int last = xs.empty() ? -1 : xs.back();
    CHECK(static_cast <int>(xs.size()) == (xs.empty() ? 0 : last - first + 1));
    return {first, last};
}

/// The pixels of @p screen, 320 a row, in colour @p c, and the box they fill: x0, y0, x1, y1
/// inclusive.
struct painted {
    std::size_t count = 0;
    int x0 = 320, y0 = 200, x1 = -1, y1 = -1;
};

painted paint(std::span <const std::uint8_t> screen, std::uint8_t c) {
    painted p;
    for (std::size_t i = 0; i < screen.size(); ++i) {
        if (screen[i] == c) {
            const int x = static_cast <int>(i % 320);
            const int y = static_cast <int>(i / 320);
            ++p.count;
            p.x0 = std::min(p.x0, x);
            p.y0 = std::min(p.y0, y);
            p.x1 = std::max(p.x1, x);
            p.y1 = std::max(p.y1, y);
        }
    }
    return p;
}

} // namespace

TEST_SUITE("demoscene::lib::quad_filler") {
    TEST_CASE("the clipped fill fills each row from its smaller end to its larger, clipped to the screen") {
        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::quad_filler polygon = demoscene::quad_filler::clipped();
        polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 20}, 1);
        CHECK(run_of(screen, 9, 1) == std::pair{-1, -1});
        for (const int y : {10, 15, 20}) {
            CAPTURE(y);
            CHECK(run_of(screen, y, 1) == std::pair{10, 50});
        }
        CHECK(run_of(screen, 21, 1) == std::pair{-1, -1});
        CHECK(std::ranges::count(screen, 1) == 11 * 41);

        std::vector <std::uint8_t> covered(64000, 0);
        demoscene::quad_filler::clipped().fill(covered, {-30, 400, 400, -30}, {-5, -5, 250, 250}, 2);
        CHECK(std::ranges::count(covered, 2) == 64000);

        std::vector <std::uint8_t> off(64000, 0);
        demoscene::quad_filler::clipped().fill(off, {10, 50, 50, 10}, {200, 200, 210, 210}, 3);
        demoscene::quad_filler::clipped().fill(off, {10, 50, 50, 10}, {-20, -20, -1, -1}, 3);
        CHECK(std::ranges::count(off, 3) == 0);
    }

    TEST_CASE("fill_face fills the corners a face names, moved by the offset") {
        const std::vector <int> xs{0, 10, 50, 50, 10};
        const std::vector <int> ys{0, 10, 10, 20, 20};
        std::vector <std::uint8_t> by_face(64000, 0);
        demoscene::quad_filler::clipped().fill_face(by_face, xs, ys, {1, 2, 3, 4}, 1, {5, 7});
        std::vector <std::uint8_t> by_corners(64000, 0);
        demoscene::quad_filler::clipped().fill(by_corners, {15, 55, 55, 15}, {17, 17, 27, 27}, 1);
        CHECK(by_face == by_corners);
        CHECK(run_of(by_face, 17, 1) == std::pair{15, 55});
        std::vector <std::uint8_t> unmoved(64000, 0);
        demoscene::quad_filler::clipped().fill_face(unmoved, xs, ys, {1, 2, 3, 4}, 1);
        CHECK(run_of(unmoved, 10, 1) == std::pair{10, 50});
    }

    TEST_CASE("the clipped fill keeps its row ends between fills, as the programs' stack does") {
        std::vector <std::uint8_t> fresh(64000, 0);
        demoscene::quad_filler::clipped().fill(fresh, {20, 30, 30, 20}, {15, 15, 15, 15}, 2);
        CHECK(run_of(fresh, 15, 2) == std::pair{0, 20});        // the other end from the table of 0s

        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::quad_filler polygon = demoscene::quad_filler::clipped();
        polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 20}, 1);
        polygon.fill(screen, {20, 30, 30, 20}, {15, 15, 15, 15}, 2);
        CHECK(run_of(screen, 15, 2) == std::pair{20, 50});      // the other end the square left
        CHECK(std::ranges::count(screen, 2) == 31);
    }

    TEST_CASE("the unclipped fill fills from one pixel left of a row's smaller end, not where an end is 0") {
        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::quad_filler polygon = demoscene::quad_filler::unclipped();
        polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 20}, 1);
        CHECK(run_of(screen, 9, 1) == std::pair{-1, -1});
        for (const int y : {10, 15, 20}) {
            CAPTURE(y);
            CHECK(run_of(screen, y, 1) == std::pair{9, 50});
        }
        CHECK(run_of(screen, 21, 1) == std::pair{-1, -1});
        polygon.fill(screen, {0, 40, 40, 0}, {30, 30, 40, 40}, 2);
        CHECK(std::ranges::count(screen, 2) == 0);

        polygon.fill(screen, {20, 30, 30, 20}, {15, 15, 15, 15}, 3);
        CHECK(run_of(screen, 15, 3) == std::pair{19, 50});      // the other end the square left
        std::vector <std::uint8_t> fresh(64000, 0);
        demoscene::quad_filler::unclipped().fill(fresh, {20, 30, 30, 20}, {15, 15, 15, 15}, 3);
        CHECK(std::ranges::count(fresh, 3) == 0);               // the other end 0, from the table

        std::vector <std::uint8_t> edges(64000, 0);
        demoscene::quad_filler::unclipped().fill(edges, {1, 319, 319, 1}, {0, 0, 199, 199}, 4);
        CHECK(std::ranges::count(edges, 4) == 64000);
    }

    TEST_CASE("the unclipped fill throws for a corner off the screen, drawing nothing") {
        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::quad_filler polygon = demoscene::quad_filler::unclipped();
        CHECK_THROWS_AS(polygon.fill(screen, {-1, 50, 50, 10}, {10, 10, 20, 20}, 1), std::out_of_range);
        CHECK_THROWS_AS(polygon.fill(screen, {10, 320, 50, 10}, {10, 10, 20, 20}, 1), std::out_of_range);
        CHECK_THROWS_AS(polygon.fill(screen, {10, 50, 50, 10}, {10, -1, 20, 20}, 1), std::out_of_range);
        CHECK_THROWS_AS(polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 200}, 1), std::out_of_range);
        CHECK(std::ranges::count(screen, 0) == 64000);
    }

    TEST_CASE("u_vga's fill fills from one left of a row's ends, rows 1 to 199 and ends 1 to 319") {
        std::vector <std::uint8_t> screen(320 * 200, 0);
        demoscene::quad_filler polygon = demoscene::quad_filler::inset_by_one();
        polygon.fill(screen, {10, 20, 20, 10}, {10, 10, 20, 20}, 5);
        const painted square = paint(screen, 5);
        CHECK(square.count == 11 * 12);
        CHECK(square.x0 == 9);
        CHECK(square.x1 == 20);
        CHECK(square.y0 == 10);
        CHECK(square.y1 == 20);
        polygon.fill(screen, {-10, 5, 5, -10}, {-10, -10, 5, 5}, 7);
        const painted top_left = paint(screen, 7);
        CHECK(top_left.count == 5 * 6);         // rows 1 to 5, columns 0 to 5
        CHECK(top_left.x0 == 0);
        CHECK(top_left.y0 == 1);
        polygon.fill(screen, {310, 330, 330, 310}, {190, 190, 210, 210}, 8);
        const painted bottom_right = paint(screen, 8);
        CHECK(bottom_right.count == 10 * 11);   // rows 190 to 199, columns 309 to 319
        CHECK(bottom_right.x1 == 319);
        CHECK(bottom_right.y1 == 199);
        polygon.fill(screen, {10, 20, 20, 10}, {200, 200, 220, 220}, 9);
        polygon.fill(screen, {10, 20, 20, 10}, {-20, -20, 0, 0}, 9);
        CHECK(paint(screen, 9).count == 0);     // below the screen, and on row 0 at most
    }

    TEST_CASE("u_vga's fill starts each call from no row ends: a row whose edges set one is not filled") {
        std::vector <std::uint8_t> screen(320 * 200, 0);
        demoscene::quad_filler polygon = demoscene::quad_filler::inset_by_one();
        polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 20}, 1);
        // Edges across a row set its first end only: a quadrilateral flat on one row leaves it
        // unfilled, where the clipped fill would reach to the end the square left
        polygon.fill(screen, {10, 20, 30, 40}, {15, 15, 15, 15}, 2);
        CHECK(std::ranges::count(screen, 2) == 0);
    }

    TEST_CASE("the fills throw for a screen of fewer than 320x200 pixels") {
        std::vector <std::uint8_t> small(320 * 199, 0);
        for (demoscene::quad_filler polygon : {demoscene::quad_filler::clipped(), demoscene::quad_filler::unclipped(),
                                               demoscene::quad_filler::inset_by_one()}) {
            CHECK_THROWS_AS(polygon.fill(small, {10, 50, 50, 10}, {10, 10, 20, 20}, 1), std::invalid_argument);
        }
        CHECK(std::ranges::count(small, 0) == 320 * 199);
    }

    TEST_CASE("a rule must keep its ends and rows on the screen, and a fill from left of an end off 0") {
        using demoscene::quad_fill_rule;
        using demoscene::quad_filler;
        CHECK_THROWS_AS(quad_filler(quad_fill_rule{.left = -1}), std::invalid_argument);
        CHECK_THROWS_AS(quad_filler(quad_fill_rule{.right = 320}), std::invalid_argument);
        CHECK_THROWS_AS(quad_filler(quad_fill_rule{.left = 10, .right = 9}), std::invalid_argument);
        CHECK_THROWS_AS(quad_filler(quad_fill_rule{.top = -1}), std::invalid_argument);
        CHECK_THROWS_AS(quad_filler(quad_fill_rule{.bottom = 200}), std::invalid_argument);
        CHECK_THROWS_AS(quad_filler(quad_fill_rule{.top = 5, .bottom = 4}), std::invalid_argument);
        CHECK_THROWS_AS(quad_filler(quad_fill_rule{.from_left_of_end = true}), std::invalid_argument);
        CHECK_NOTHROW(quad_filler(quad_fill_rule{.left = 1, .from_left_of_end = true}));
        CHECK_NOTHROW(quad_filler(quad_fill_rule{.from_left_of_end = true, .skip_zero_end = true}));
        CHECK_NOTHROW(quad_filler(quad_fill_rule{.left = 319, .top = 199}));
    }
}
