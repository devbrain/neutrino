//
// Pictures onto a screen of palette indices: drawn, keyed, or-ed and added, and rectangles
// copied, each clipped to the screen.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

#include <pictures/picture.hh>
#include <raster/draw_picture.hh>

#include <neutrino/geometry_types.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

using bytes = std::vector <std::uint8_t>;
using lit = std::vector <std::array <int, 3>>;

// GenerateQuadraticSprite(6, 4, 40, 1, 1)'s pixels: a block of 40s with a border of 0s
const bytes smoothed{0, 0, 0, 0, 0, 0, 0, 0, 40, 40, 40, 0, 0, 0, 40, 40, 40, 0, 0, 0, 40, 40, 40, 0};

} // namespace

TEST_SUITE("demoscene::lib::draw_picture") {
    TEST_CASE("a picture is drawn over the screen, clipped to its columns and rows on every side") {
        bytes screen(320 * 200, 0);
        demoscene::draw_picture(screen, 320, -3, 197, {6, 4, smoothed});
        CHECK(lit_pixels(screen, 320) == lit{{0, 198, 40}, {1, 198, 40}, {0, 199, 40}, {1, 199, 40}});
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::draw_picture(screen, 320, 316, -2, {6, 4, smoothed});
        CHECK(lit_pixels(screen, 320) == lit{{318, 0, 40}, {319, 0, 40}, {318, 1, 40}, {319, 1, 40}});
        // the rows are the screen's size over its width: a screen of 3 rows of 4
        bytes small(12, 9);
        const bytes two_by_two{1, 2, 3, 4};
        demoscene::draw_picture(small, 4, 3, 2, {2, 2, two_by_two});
        CHECK(small == bytes{9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 1});
        // wholly off it, or empty: nothing
        for (const auto& [x, y] : {std::array {4, 0}, std::array {-2, 0}, std::array {0, 3}, std::array {0, -2}}) {
            CAPTURE(x);
            CAPTURE(y);
            bytes untouched(12, 9);
            demoscene::draw_picture(untouched, 4, x, y, {2, 2, two_by_two});
            CHECK(untouched == bytes(12, 9));
        }
        demoscene::draw_picture(small, 4, 0, 0, {0, 0, {}});
        CHECK(small == bytes{9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 1});
        // a screen inside a longer buffer: nothing past its rows is written
        bytes buffer(16, 9);
        demoscene::draw_picture(std::span(buffer).first(12), 4, 0, 2, {2, 2, two_by_two});
        CHECK(buffer == bytes{9, 9, 9, 9, 9, 9, 9, 9, 1, 2, 9, 9, 9, 9, 9, 9});
    }

    TEST_CASE("a keyed picture leaves its key's pixels; or_keyed ors the rest in") {
        const bytes sprite{1, 0, 2, 3, 4, 0};
        bytes screen(4 * 2, 0x10);
        demoscene::draw_picture(screen, 4, 1, 0, {3, 2, sprite}, {.op = demoscene::picture_op::keyed});
        CHECK(screen == bytes{0x10, 1, 0x10, 2, 0x10, 3, 4, 0x10});
        demoscene::draw_picture(screen, 4, 0, 0, {3, 2, sprite}, {.op = demoscene::picture_op::keyed, .key = 4});
        CHECK(screen == bytes{1, 0, 2, 2, 3, 3, 0, 0x10});
        std::ranges::fill(screen, std::uint8_t{0x10});
        demoscene::draw_picture(screen, 4, 0, 0, {3, 2, sprite}, {.op = demoscene::picture_op::or_keyed, .key = 2});
        CHECK(screen == bytes{0x11, 0x10, 0x10, 0x10, 0x13, 0x14, 0x10, 0x10});
    }

    TEST_CASE("an added picture's sums are held to the ceiling") {
        bytes screen(320 * 200, 0);
        std::fill_n(screen.begin() + 315, 5, std::uint8_t{200});
        std::fill_n(screen.begin() + 320 + 315, 5, std::uint8_t{200});
        demoscene::draw_picture(screen, 320, 316, -2, {6, 4, smoothed},
                                {.op = demoscene::picture_op::add_saturated, .ceiling = 230});
        CHECK(lit_pixels(screen, 320) == lit{{315, 0, 200}, {316, 0, 200}, {317, 0, 200}, {318, 0, 230},
                                             {319, 0, 230}, {315, 1, 200}, {316, 1, 200}, {317, 1, 200},
                                             {318, 1, 230}, {319, 1, 230}});
        bytes one{250};
        const bytes ten{10};
        demoscene::draw_picture(one, 1, 0, 0, {1, 1, ten}, {.op = demoscene::picture_op::add_saturated});
        CHECK(one == bytes{255});
        one = {245};
        demoscene::draw_picture(one, 1, 0, 0, {1, 1, ten}, {.op = demoscene::picture_op::add_saturated});
        CHECK(one == bytes{255});
        one = {244};
        demoscene::draw_picture(one, 1, 0, 0, {1, 1, ten}, {.op = demoscene::picture_op::add_saturated});
        CHECK(one == bytes{254});
    }

    TEST_CASE("draw_picture throws for rows of no pixels and for a picture short of its size") {
        bytes screen(16, 0);
        const bytes four{1, 2, 3, 4};
        CHECK_THROWS_AS(demoscene::draw_picture(screen, 0, 0, 0, {2, 2, four}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::draw_picture(screen, -4, 0, 0, {2, 2, four}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::draw_picture(screen, 4, 0, 0, {3, 2, four}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::draw_picture(screen, 4, 0, 0, {-1, 2, four}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::draw_picture(screen, 4, 0, 0, {2, -1, four}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::draw_picture(screen, 4, 0, 0, {-1, 0, four}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::draw_picture(screen, 4, 0, 0, {0, -1, four}), std::invalid_argument);
        CHECK(screen == bytes(16, 0));
    }

    TEST_CASE("a picture is drawn as its view: its width, height and pixels") {
        demoscene::picture p;
        p.width = 2;
        p.height = 1;
        p.pixels = {7, 8};
        const demoscene::picture_view view = p;
        CHECK(view.width == 2);
        CHECK(view.height == 1);
        CHECK(view.pixels.data() == p.pixels.data());
        CHECK(view.pixels.size() == 2u);
        bytes screen(3, 0);
        demoscene::draw_picture(screen, 3, 1, 0, p);
        CHECK(screen == bytes{0, 7, 8});
    }

    TEST_CASE("copy_rect copies a rectangle to the same place, clipped to both screens") {
        bytes from(5 * 4);
        for (std::size_t i = 0; i < from.size(); ++i) {
            from[i] = static_cast <std::uint8_t>(i + 1);
        }
        bytes to(5 * 4, 0);
        demoscene::copy_rect(to, from, 5, neutrino::rect{1, 1, 2, 2});
        CHECK(lit_pixels(to, 5) == lit{{1, 1, 7}, {2, 1, 8}, {1, 2, 12}, {2, 2, 13}});
        std::ranges::fill(to, std::uint8_t{0});
        demoscene::copy_rect(to, from, 5, neutrino::rect{-1, 3, 3, 4});     // off the left and bottom
        CHECK(lit_pixels(to, 5) == lit{{0, 3, 16}, {1, 3, 17}});
        std::ranges::fill(to, std::uint8_t{0});
        demoscene::copy_rect(to, from, 5, neutrino::rect{4, -1, 3, 2});     // off the right and top
        CHECK(lit_pixels(to, 5) == lit{{4, 0, 5}});
        // the shorter screen's rows bound it
        bytes two_rows(5 * 2, 0);
        demoscene::copy_rect(two_rows, from, 5, neutrino::rect{0, 1, 1, 3});
        CHECK(lit_pixels(two_rows, 5) == lit{{0, 1, 6}});
        demoscene::copy_rect(to, std::span <const std::uint8_t>(from).first(5), 5, neutrino::rect{0, 0, 1, 3});
        CHECK(to[0] == 1);
        CHECK(to[5] == 0);
        const bytes before = to;
        demoscene::copy_rect(to, from, 5, neutrino::rect{0, 0, 0, 3});
        CHECK(to == before);
        CHECK_THROWS_AS(demoscene::copy_rect(to, from, 0, neutrino::rect{0, 0, 1, 1}), std::invalid_argument);
    }
}
