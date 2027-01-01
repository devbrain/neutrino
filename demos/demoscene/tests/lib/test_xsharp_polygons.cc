//
// Michael Abrash's X-Sharp fills on mode X's page: FillRectangleX, FillConvexPolygon with its
// edges' Bresenham steps, and DrawTexturedPolygon, each held to the page; and DrawPObject's faces
// drawn with them, culled, lit and kept in the rectangle to erase.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include <geometry/xsharp_object.hh>
#include <neutrino/geometry_types.hh>
#include <raster/xsharp_polygons.hh>
#include <screen/xsharp_color.hh>

using namespace demoscene;

namespace {

using page_pixels = std::vector <std::uint8_t>;

page_pixels blank_page() {
    return page_pixels(static_cast <std::size_t>(xsharp::page_size.width * xsharp::page_size.height), 0);
}

std::uint8_t at(const page_pixels& page, int x, int y) {
    return page[static_cast <std::size_t>(y * xsharp::page_size.width + x)];
}

/// How many of @p page's pixels are @p c, and whether they are exactly those of the rectangle
/// from (@p left, @p top) to before (@p right, @p bottom).
bool only_rectangle(const page_pixels& page, std::uint8_t c, int left, int top, int right, int bottom) {
    std::size_t inside = 0;
    for (int y = 0; y < xsharp::page_size.height; ++y) {
        for (int x = 0; x < xsharp::page_size.width; ++x) {
            const bool in = x >= left && x < right && y >= top && y < bottom;
            if ((at(page, x, y) == c) != in) {
                return false;
            }
            inside += in ? 1 : 0;
        }
    }
    return inside == static_cast <std::size_t>((right - left) * (bottom - top));
}

/// An object whose vertices are shown at @p on_screen, its faces @p faces, each with 4 corners.
xsharp::object object_on_screen(std::vector <neutrino::point> on_screen, std::vector <std::array <int, 4>> faces) {
    xsharp::object o;
    o.on_screen = std::move(on_screen);
    for (const std::array <int, 4>& f : faces) {
        o.mesh.faces.push_back({0, 4, f});
    }
    return o;
}

bool erase_is(const xsharp::rect& r, int left, int top, int right, int bottom) {
    return r.left == left && r.top == top && r.right == right && r.bottom == bottom;
}

} // namespace

TEST_SUITE("demoscene::lib::xsharp_polygons") {
    TEST_CASE("FillRectangleX fills from the left and top to before the right and bottom") {
        page_pixels page = blank_page();
        xsharp::fill_rectangle(page, {3, 4, 10, 6}, 7);
        CHECK(only_rectangle(page, 7, 3, 4, 10, 6));
        // the empty rectangles: the reset one, and those no wider or no taller than nothing
        for (const xsharp::rect& r : {xsharp::rect{}, xsharp::rect{5, 5, 5, 9}, xsharp::rect{5, 9, 8, 9},
                                      xsharp::rect{9, 0, 3, 4}}) {
            page_pixels untouched = blank_page();
            xsharp::fill_rectangle(untouched, r, 7);
            CHECK(std::ranges::count(untouched, 7) == 0);
        }
        page_pixels whole = blank_page();
        xsharp::fill_rectangle(whole, {0, 0, 320, 240}, 1);
        CHECK(std::ranges::count(whole, 1) == 320 * 240);
        // held to the page
        page_pixels past = blank_page();
        xsharp::fill_rectangle(past, {-5, -3, 4, 2}, 7);
        CHECK(only_rectangle(past, 7, 0, 0, 4, 2));
        page_pixels corner = blank_page();
        xsharp::fill_rectangle(corner, {315, 235, 330, 250}, 7);
        CHECK(only_rectangle(corner, 7, 315, 235, 320, 240));
        page_pixels off = blank_page();
        xsharp::fill_rectangle(off, {400, 10, 500, 20}, 7);
        xsharp::fill_rectangle(off, {10, -30, 20, -10}, 7);
        CHECK(std::ranges::count(off, 7) == 0);
        page_pixels small(100, 0);
        CHECK_THROWS_AS(xsharp::fill_rectangle(small, {0, 0, 1, 1}, 1), std::invalid_argument);
    }

    TEST_CASE("a convex polygon fills its rows from its left edge to before its right") {
        // a square with a flat top: its top row to the one before its bottom
        page_pixels page = blank_page();
        const std::array <neutrino::point, 4> square{{{10, 10}, {20, 10}, {20, 20}, {10, 20}}};
        xsharp::fill_polygon(page, square, 5);
        CHECK(only_rectangle(page, 5, 10, 10, 20, 20));
        // the same corners from another first one, or the other way round, fill the same
        for (const std::array <neutrino::point, 4>& corners :
             {std::array <neutrino::point, 4>{{{20, 20}, {10, 20}, {10, 10}, {20, 10}}},
              std::array <neutrino::point, 4>{{{10, 10}, {10, 20}, {20, 20}, {20, 10}}}}) {
            page_pixels again = blank_page();
            xsharp::fill_polygon(again, corners, 5);
            CHECK(again == page);
        }
        // a pointed top: its row left out, then each row 2 wider, its sides diagonal
        page_pixels triangle = blank_page();
        const std::array <neutrino::point, 3> pointed{{{10, 0}, {20, 10}, {0, 10}}};
        xsharp::fill_polygon(triangle, pointed, 9);
        CHECK(std::ranges::count(triangle, 9) == 90);
        for (int y = 0; y < 10; ++y) {
            CAPTURE(y);
            for (int x = 0; x < 20; ++x) {
                CHECK((at(triangle, x, y) == 9) == (y > 0 && x >= 10 - y && x <= 9 + y));
            }
        }
        // the other way round: the edges found by the turn at the top, the same fill
        page_pixels reversed = blank_page();
        xsharp::fill_polygon(reversed, std::array <neutrino::point, 3>{{{10, 0}, {0, 10}, {20, 10}}}, 9);
        CHECK(reversed == triangle);
    }

    TEST_CASE("a steep and a shallow edge step as Bresenham steps, a pointed top's row left out") {
        page_pixels page = blank_page();
        const std::array <neutrino::point, 4> corners{{{3, 0}, {12, 2}, {12, 10}, {0, 10}}};
        xsharp::fill_polygon(page, corners, 4);
        // the left side from (3, 0) to (0, 10), 3 across 10 down: a column left each time its
        // error term, from 1 − 10, passes 0 after 3 is added a row; the right side 1 less, from
        // (2, 0) to (11, 2), 4 a row and 1 more when its error, 1 a row, passes 0, then down
        const std::array <int, 9> starts{3, 3, 3, 2, 2, 2, 1, 1, 1};
        CHECK(std::ranges::count(page.begin(), page.begin() + 320, 4) == 0);
        for (int y = 1; y < 10; ++y) {
            CAPTURE(y);
            const int start = starts[static_cast <std::size_t>(y - 1)];
            const int end = y == 1 ? 7 : 11;
            for (int x = 0; x < 14; ++x) {
                CHECK((at(page, x, y) == 4) == (x >= start && x <= end));
            }
        }
        CHECK(std::ranges::count(page, 4) == 5 + 2 * 9 + 3 * 10 + 3 * 11);
    }

    TEST_CASE("a polygon past the page's edges is held to it, and one with no height fills nothing") {
        page_pixels page = blank_page();
        xsharp::fill_polygon(page, std::array <neutrino::point, 4>{{{-5, -5}, {5, -5}, {5, 5}, {-5, 5}}}, 3);
        CHECK(only_rectangle(page, 3, 0, 0, 5, 5));
        page_pixels corner = blank_page();
        xsharp::fill_polygon(corner, std::array <neutrino::point, 4>{{{315, 235}, {325, 235}, {325, 245}, {315, 245}}},
                             3);
        CHECK(only_rectangle(corner, 3, 315, 235, 320, 240));
        page_pixels off = blank_page();
        xsharp::fill_polygon(off, std::array <neutrino::point, 4>{{{400, 10}, {410, 10}, {410, 20}, {400, 20}}}, 3);
        xsharp::fill_polygon(off, std::array <neutrino::point, 4>{{{10, -30}, {20, -30}, {20, -20}, {10, -20}}}, 3);
        xsharp::fill_polygon(off, std::array <neutrino::point, 3>{{{10, 10}, {20, 10}, {30, 10}}}, 3);
        xsharp::fill_polygon(off, std::span <const neutrino::point>{}, 3);
        // the row count is 16 bits: 33000 rows are below 0, so nothing
        xsharp::fill_polygon(off, std::array <neutrino::point, 4>{{{10, -20000}, {20, -20000}, {20, 13000},
                                                                   {10, 13000}}},
                            3);
        CHECK(std::ranges::count(off, 3) == 0);
        // 32767 rows are drawn, those on the page
        page_pixels tall = blank_page();
        xsharp::fill_polygon(tall, std::array <neutrino::point, 4>{{{10, -32000}, {20, -32000}, {20, 767}, {10, 767}}},
                             3);
        CHECK(only_rectangle(tall, 3, 10, 0, 20, 240));
        page_pixels small(320, 0);
        CHECK_THROWS_AS(xsharp::fill_polygon(small, std::array <neutrino::point, 3>{{{1, 0}, {2, 2}, {0, 2}}}, 1),
                        std::invalid_argument);
    }

    TEST_CASE("a textured polygon takes each pixel's texel at its place rounded, from half a step in") {
        // a 4x4 texture, texel i is i; the square's texture corners 0 to 3 across 4 pixels
        std::array <std::uint8_t, 16> texels{};
        std::iota(texels.begin(), texels.end(), std::uint8_t{0});
        const xsharp::texture texture{texels, 4};
        const std::array <neutrino::point, 4> places{{{0, 0}, {3, 0}, {3, 3}, {0, 3}}};
        page_pixels page = blank_page();
        xsharp::fill_rectangle(page, {0, 0, 10, 10}, 99);
        xsharp::draw_textured_polygon(page, std::array <neutrino::point, 4>{{{0, 0}, {4, 0}, {4, 4}, {0, 4}}}, places,
                                      texture);
        // across: 0.375, 1.125, 1.875, 2.625 and 0.75 a pixel, rounded: 0 to 3; down: 0.75 a row
        // from 0, rounded: rows 0, 1, 2, 2
        const std::array <int, 4> rows{0, 1, 2, 2};
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(at(page, x, y) == x + 4 * rows[static_cast <std::size_t>(y)]);
            }
            CHECK(at(page, 4, y) == 99);
        }
        CHECK(at(page, 0, 4) == 99);
        // two pixels clipped at the left: the place moved on by two steps, rounded
        page_pixels clipped = blank_page();
        xsharp::draw_textured_polygon(clipped, std::array <neutrino::point, 4>{{{-2, 0}, {2, 0}, {2, 4}, {-2, 4}}},
                                      places, texture);
        CHECK(at(clipped, 0, 0) == 2);
        CHECK(at(clipped, 1, 0) == 3);
        CHECK(at(clipped, 1, 3) == 11);
        CHECK(at(clipped, 2, 0) == 0);
        // mirrored: the places from 3 down to 0, −0.75 a pixel, from 2.625
        page_pixels mirrored = blank_page();
        xsharp::draw_textured_polygon(mirrored, std::array <neutrino::point, 4>{{{0, 0}, {4, 0}, {4, 4}, {0, 4}}},
                                      std::array <neutrino::point, 4>{{{3, 0}, {0, 0}, {0, 3}, {3, 3}}}, texture);
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(at(mirrored, x, y) == 3 - x + 4 * rows[static_cast <std::size_t>(y)]);
            }
        }
    }

    TEST_CASE("a place left of the texture rounds down, to the row before's last texel") {
        std::array <std::uint8_t, 16> texels{};
        std::iota(texels.begin(), texels.end(), std::uint8_t{0});
        // texture corners -2 to 1 across 2 pixels: 1.5 a pixel from -1.25, rounded -1 and 0; rows
        // 1 and 2
        page_pixels page = blank_page();
        xsharp::draw_textured_polygon(page, std::array <neutrino::point, 4>{{{0, 0}, {2, 0}, {2, 2}, {0, 2}}},
                                      std::array <neutrino::point, 4>{{{-2, 1}, {1, 1}, {1, 3}, {-2, 3}}},
                                      xsharp::texture{texels, 4});
        CHECK(at(page, 0, 0) == 3);
        CHECK(at(page, 1, 0) == 4);
        CHECK(at(page, 0, 1) == 7);
        CHECK(at(page, 1, 1) == 8);
    }

    TEST_CASE("a textured polygon ends at the page's bottom, and leaves the pixels of texels past its texture") {
        std::array <std::uint8_t, 16> texels{};
        texels.fill(6);
        const std::array <neutrino::point, 4> places{{{0, 0}, {3, 0}, {3, 3}, {0, 3}}};
        page_pixels page = blank_page();
        xsharp::draw_textured_polygon(page, std::array <neutrino::point, 4>{{{0, 230}, {4, 230}, {4, 250}, {0, 250}}},
                                      places, xsharp::texture{texels, 4});
        CHECK(std::ranges::count(page, 6) == 4 * 10);
        // a texture 2x2, its places 0 to 3: the texels at its columns 0 to 3 and rows 0, 1, 2, 2,
        // column + 2 · row, those from 4 on past it
        const std::array <std::uint8_t, 4> two_by_two{1, 2, 3, 4};
        page_pixels past = blank_page();
        xsharp::fill_rectangle(past, {0, 0, 10, 10}, 99);
        xsharp::draw_textured_polygon(past, std::array <neutrino::point, 4>{{{0, 0}, {4, 0}, {4, 4}, {0, 4}}}, places,
                                      xsharp::texture{two_by_two, 2});
        CHECK(at(past, 0, 0) == 1);
        CHECK(at(past, 3, 0) == 4);
        CHECK(at(past, 1, 1) == 4);
        CHECK(at(past, 2, 1) == 99);
        CHECK(at(past, 0, 2) == 99);
        CHECK(std::ranges::count(past, 99) == 100 - 6);
        CHECK_THROWS_AS(xsharp::draw_textured_polygon(past, std::array <neutrino::point, 4>{{{0, 0}, {4, 0}, {4, 4},
                                                                                             {0, 4}}},
                                                     std::span <const neutrino::point>{places.data(), 3},
                                                     xsharp::texture{texels, 4}),
                        std::invalid_argument);
        page_pixels small(10, 0);
        CHECK_THROWS_AS(xsharp::draw_textured_polygon(small, std::array <neutrino::point, 3>{{{0, 0}, {4, 0}, {0, 4}}},
                                                      places, xsharp::texture{texels, 4}),
                        std::invalid_argument);
    }

    TEST_CASE("DrawPObject draws the faces turned to the viewer, unshaded, and keeps them in the erase rectangle") {
        const std::vector <neutrino::point> square{{10, 10}, {20, 10}, {20, 20}, {10, 20}};
        // the first face clockwise on the screen, the second the other way round
        const xsharp::object o = object_on_screen(square, {{0, 1, 2, 3}, {0, 3, 2, 1}});
        const std::array <xsharp::face_paint, 2> paints{{{.color_index = 5}, {.color_index = 6}}};
        page_pixels page = blank_page();
        xsharp::rect erase;
        xsharp::draw_object(page, o, paints, xsharp::lights{}, erase);
        CHECK(only_rectangle(page, 5, 10, 10, 20, 20));
        CHECK(erase_is(erase, 10, 10, 20, 20));
        // the rectangle only grows, held to the page
        const xsharp::object past = object_on_screen({{-5, -5}, {5, -5}, {5, 5}, {-5, 5}}, {{0, 1, 2, 3}});
        xsharp::draw_object(page, past, paints, xsharp::lights{}, erase);
        CHECK(erase_is(erase, 0, 0, 20, 20));
        // fewer paints than faces, and a face of 5 corners
        CHECK_THROWS_AS(xsharp::draw_object(page, o, std::span <const xsharp::face_paint>{paints.data(), 1},
                                            xsharp::lights{}, erase),
                        std::invalid_argument);
        xsharp::object five = o;
        five.mesh.faces[0].corners = 5;
        CHECK_THROWS_AS(xsharp::draw_object(page, five, paints, xsharp::lights{}, erase), std::invalid_argument);
        five.mesh.faces[0].corners = 2;
        CHECK_THROWS_AS(xsharp::draw_object(page, five, paints, xsharp::lights{}, erase), std::invalid_argument);
    }

    TEST_CASE("DrawPObject culls on the corners' differences in 16 bits") {
        // 32760 to −32766 is 10 across in 16 bits: clockwise, so drawn; its left edge, at −32766,
        // and its right, at 32759, fill rows 0 to 9 across the page
        const xsharp::object o = object_on_screen({{32760, 0}, {-32766, 0}, {-32766, 10}, {32760, 10}},
                                                  {{0, 1, 2, 3}});
        const std::array <xsharp::face_paint, 1> paints{{{.color_index = 5}}};
        page_pixels page = blank_page();
        xsharp::rect erase;
        xsharp::draw_object(page, o, paints, xsharp::lights{}, erase);
        CHECK(erase_is(erase, 0, 0, 320, 10));
        CHECK(only_rectangle(page, 5, 0, 0, 320, 10));
    }

    TEST_CASE("DrawPObject lights a face by the ambient light and the spotlights falling on its front") {
        xsharp::object o = object_on_screen({{10, 10}, {20, 10}, {20, 20}, {10, 20}}, {{0, 1, 2, 3}});
        // its unit normal from its first corner, at 0, to its end, vertex 4, along z
        o.mesh.faces[0].normal_end = 4;
        o.in_view = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 65536}};
        const auto index_drawn = [&o](const xsharp::face_paint& paint, const xsharp::lights& lights) {
            page_pixels page = blank_page();
            xsharp::rect erase;
            xsharp::draw_object(page, o, std::span <const xsharp::face_paint>{&paint, 1}, lights, erase);
            return at(page, 15, 15);
        };
        const xsharp::face_paint lit{.ambient = true, .diffuse = true, .color = {255, 255, 255}};
        xsharp::lights lights{.ambient_on = true, .ambient = {0, 6554, 0}};
        // white under green 0.1: 26 of green, pure green's 128 + 26 / 4
        CHECK(index_drawn(lit, lights) == 134);
        // not where the face takes no ambient light
        CHECK(index_drawn({.diffuse = true, .color = {255, 255, 255}}, lights) == 192);
        lights.ambient_on = false;
        CHECK(index_drawn(lit, lights) == 192);
        // a spot of green 0.5 straight on: 128 of green
        lights.spots[1] = {true, {0, 0, 65536}, {0, 32768, 0}};
        CHECK(index_drawn(lit, lights) == 160);
        // a spot's strength times its cosine rounded: 257 · 0.5 is 128.5 of 65536, so 129, and
        // white times 129 / 65536 is 1 of green, rounded, pure green's first
        xsharp::lights faint;
        faint.spots[2] = {true, {0, 0, 32768}, {0, 257, 0}};
        CHECK(index_drawn(lit, faint) == 128);
        faint.spots[2].strength = {257, 0, 0};
        CHECK(index_drawn(lit, faint) == 64);
        // 1799 · 0.5 rounded is 900, and white times 900 / 65536 is 4 of blue: pure blue's second
        faint.spots[2].strength = {0, 0, 1799};
        CHECK(index_drawn(lit, faint) == 193);
        // not where the face takes no spots, nor from behind, nor off
        CHECK(index_drawn({.ambient = true, .color = {255, 255, 255}}, lights) == 192);
        lights.spots[1].towards = {0, 0, -65536};
        CHECK(index_drawn(lit, lights) == 192);
        lights.spots[1] = {false, {0, 0, 65536}, {0, 32768, 0}};
        CHECK(index_drawn(lit, lights) == 192);
        // a textured face takes its texture, unlit
        const std::array <std::uint8_t, 1> texel{77};
        CHECK(index_drawn({.textured = true, .texture = {texel, 1}}, lights) == 77);
    }
}
