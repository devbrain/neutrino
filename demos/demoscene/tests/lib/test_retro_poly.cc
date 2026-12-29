//
// The RETRO library's polygon fills and walks, against what the library drew.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

#include <raster/retro_gfx.hh>
#include <raster/retro_poly.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::lib::retro_poly") {
    TEST_CASE("RETRO's fills and line draw what the library's draw, clipped to the screen") {
        using demoscene::retro_poly::polygon_point;
        // What the library's RETRO_DrawFlatPolygon made of a quadrilateral off the top left and a
        // triangle off the bottom right
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const std::array <polygon_point, 4> quad{{{.x = -6.5f, .y = -3.2f}, {.x = 8.7f, .y = -1.1f},
                                                  {.x = 6.2f, .y = 5.8f}, {.x = -4.1f, .y = 4.4f}}};
        const std::array <polygon_point, 3> corner{{{.x = 315.5f, .y = 235.3f}, {.x = 325.2f, .y = 238.9f},
                                                    {.x = 318.1f, .y = 245.7f}}};
        demoscene::retro_poly::draw_flat_polygon(screen, quad, 3);
        demoscene::retro_poly::draw_flat_polygon(screen, corner, 4);
        const std::vector <std::array <int, 3>> flat{
            {0, 0, 3}, {1, 0, 3}, {2, 0, 3}, {3, 0, 3}, {4, 0, 3}, {5, 0, 3}, {6, 0, 3}, {7, 0, 3}, {0, 1, 3},
            {1, 1, 3}, {2, 1, 3}, {3, 1, 3}, {4, 1, 3}, {5, 1, 3}, {6, 1, 3}, {0, 2, 3}, {1, 2, 3}, {2, 2, 3},
            {3, 2, 3}, {4, 2, 3}, {5, 2, 3}, {6, 2, 3}, {0, 3, 3}, {1, 3, 3}, {2, 3, 3}, {3, 3, 3}, {4, 3, 3},
            {5, 3, 3}, {6, 3, 3}, {0, 4, 3}, {1, 4, 3}, {2, 4, 3}, {3, 4, 3}, {4, 4, 3}, {5, 4, 3}, {315, 236, 4},
            {316, 236, 4}, {317, 236, 4}, {316, 237, 4}, {317, 237, 4}, {318, 237, 4}, {319, 237, 4},
            {316, 238, 4}, {317, 238, 4}, {318, 238, 4}, {319, 238, 4}, {316, 239, 4}, {317, 239, 4},
            {318, 239, 4}, {319, 239, 4}};
        CHECK(lit_pixels(screen, 320) == flat);

        // RETRO_DrawGouraudPolygon's colours stepped along the edges and the rows
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> blended{{{.x = 100.2f, .y = 50.5f, .c = 10},
                                                     {.x = 108.7f, .y = 53.1f, .c = 30},
                                                     {.x = 102.4f, .y = 56.9f, .c = 20}}};
        demoscene::retro_poly::draw_gouraud_polygon(screen, blended);
        const std::vector <std::array <int, 3>> gouraud{
            {100, 51, 11}, {101, 51, 13}, {102, 51, 15}, {100, 52, 13}, {101, 52, 15}, {102, 52, 17},
            {103, 52, 19}, {104, 52, 21}, {105, 52, 23}, {101, 53, 14}, {102, 53, 16}, {103, 53, 18},
            {104, 53, 20}, {105, 53, 22}, {106, 53, 24}, {107, 53, 26}, {101, 54, 16}, {102, 54, 18},
            {103, 54, 20}, {104, 54, 22}, {105, 54, 24}, {106, 54, 26}, {101, 55, 17}, {102, 55, 19},
            {103, 55, 21}, {104, 55, 23}};
        CHECK(lit_pixels(screen, 320) == gouraud);

        // Off the left edge: the colours step across the pixels not drawn too
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> left{{{.x = -4.3f, .y = 30.2f, .c = 10},
                                                  {.x = 5.6f, .y = 31.1f, .c = 30},
                                                  {.x = -1.2f, .y = 36.8f, .c = 20}}};
        demoscene::retro_poly::draw_gouraud_polygon(screen, left);
        const std::vector <std::array <int, 3>> gouraud_left{
            {0, 31, 17}, {1, 31, 19}, {2, 31, 21}, {3, 31, 23}, {4, 31, 25}, {0, 32, 18}, {1, 32, 20},
            {2, 32, 22}, {3, 32, 24}, {0, 33, 18}, {1, 33, 20}, {2, 33, 22}, {0, 34, 19}, {1, 34, 21}};
        CHECK(lit_pixels(screen, 320) == gouraud_left);

        // RETRO_DrawPhongPolygon's normals from facing the light to facing away, its colours held to
        // 5 to 14
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> shone{{{.x = 60.5f, .y = 20.2f, .nz = -1},
                                                   {.x = 68.9f, .y = 22.4f, .nz = 1},
                                                   {.x = 61.3f, .y = 26.8f, .nx = 1}}};
        demoscene::retro_poly::draw_phong_polygon(screen, shone, {.nz = -1, .nn = 1, .c = 5, .cintensity = 10});
        const std::vector <std::array <int, 3>> phong{
            {60, 21, 14}, {61, 21, 14}, {62, 21, 14}, {63, 21, 14}, {60, 22, 14}, {61, 22, 13}, {62, 22, 12},
            {63, 22, 8}, {64, 22, 5}, {65, 22, 5}, {66, 22, 5}, {67, 22, 5}, {60, 23, 12}, {61, 23, 11},
            {62, 23, 8}, {63, 23, 5}, {64, 23, 5}, {65, 23, 5}, {66, 23, 5}, {60, 24, 10}, {61, 24, 8},
            {62, 24, 5}, {63, 24, 5}, {64, 24, 5}, {61, 25, 8}, {62, 25, 5}};
        CHECK(lit_pixels(screen, 320) == phong);

        // Every normal facing the light: c + cintensity, held to the colour below it
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> facing{{{.x = 80.2f, .y = 30.1f, .nz = -1},
                                                    {.x = 86.7f, .y = 31.4f, .nz = -1},
                                                    {.x = 81.3f, .y = 35.9f, .nz = -1}}};
        demoscene::retro_poly::draw_phong_polygon(screen, facing, {.nz = -1, .nn = 1, .c = 5, .cintensity = 10});
        CHECK(std::ranges::count(screen, std::uint8_t{14}) == 18);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 240 - 18);

        // On the VGA's 200 rows: what the library drew on its 240, less the rows past 199
        std::vector <std::uint8_t> vga(320 * 200, 0);
        const std::array <polygon_point, 3> low{{{.x = 10.5f, .y = 196.2f, .c = 7},
                                                 {.x = 14.8f, .y = 197.1f, .c = 9},
                                                 {.x = 11.2f, .y = 203.9f, .c = 8}}};
        demoscene::retro_poly::draw_gouraud_polygon(vga, low);
        const std::vector <std::array <int, 3>> clipped{
            {10, 197, 7}, {11, 197, 7}, {12, 197, 8}, {13, 197, 8}, {10, 198, 7}, {11, 198, 7}, {12, 198, 8},
            {13, 198, 8}, {10, 199, 7}, {11, 199, 7}, {12, 199, 8}};
        CHECK(lit_pixels(vga, 320) == clipped);

        // RETRO_DrawLine on the top row, off the left, off the bottom right, a point, and drawn backwards
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_gfx::draw_line(screen, 100, 0, 104, 1, 6);
        demoscene::retro_gfx::draw_line(screen, -3, 5, 4, 7, 2);
        demoscene::retro_gfx::draw_line(screen, 318, 230, 322, 245, 3);
        demoscene::retro_gfx::draw_line(screen, 50, 50, 50, 50, 4);
        demoscene::retro_gfx::draw_line(screen, 30, 12, 26, 10, 5);
        const std::vector <std::array <int, 3>> lines{
            {100, 0, 6}, {101, 0, 6}, {102, 0, 6}, {103, 1, 6}, {104, 1, 6}, {0, 6, 2}, {1, 6, 2}, {2, 6, 2},
            {3, 7, 2}, {4, 7, 2}, {26, 10, 5}, {27, 11, 5}, {28, 11, 5}, {29, 12, 5}, {30, 12, 5}, {50, 50, 4},
            {318, 230, 3}, {318, 231, 3}, {318, 232, 3}, {318, 233, 3}, {319, 234, 3}, {319, 235, 3},
            {319, 236, 3}};
        CHECK(lit_pixels(screen, 320) == lines);
    }

    TEST_CASE("RETRO's shaded texture fills draw what RETRO's draw where every coordinate varies") {
        using demoscene::retro_poly::polygon_point;
        std::vector <std::uint8_t> texmap(256 * 256);
        std::vector <std::uint8_t> envmap(256 * 256);
        std::vector <std::uint8_t> bumpmap(256 * 256);
        for (std::size_t i = 0; i < texmap.size(); ++i) {
            const std::size_t u = i % 256;
            const std::size_t v = i / 256;
            texmap[i] = static_cast <std::uint8_t>((u * 7 + v * 3) % 32);
            envmap[i] = static_cast <std::uint8_t>((u + 2 * v) % 256);
            bumpmap[i] = static_cast <std::uint8_t>((u * 3 + v * 5) % 256);
        }
        std::vector <std::uint8_t> table(4096);
        for (std::size_t i = 0; i < table.size(); ++i) {
            table[i] = static_cast <std::uint8_t>((i * 37 + i / 128) % 256);
        }
        // a quad leaning both ways
        std::array <polygon_point, 4> quad{{
            {.x = 30, .y = 20, .c = 10, .u = 5, .v = 9, .e = 12, .w = 40},
            {.x = 150, .y = 35, .c = 90, .u = 200, .v = 30, .e = 230, .w = 60},
            {.x = 170, .y = 140, .c = 120, .u = 180, .v = 250, .e = 200, .w = 220},
            {.x = 40, .y = 120, .c = 30, .u = 20, .v = 190, .e = 25, .w = 180},
        }};
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const auto drawn = [&screen](std::uint8_t under, const auto& fill) {
            std::ranges::fill(screen, under);
            fill();
            return fnv1a(screen);
        };
        namespace poly = demoscene::retro_poly;
        CHECK(drawn(0, [&] { poly::draw_texmap_gouraud_polygon(screen, quad, texmap, table); }) == 0xc8df8e16);
        CHECK(drawn(0, [&] { poly::draw_texmap_envmap_polygon(screen, quad, texmap, envmap, table, 9); }) ==
              0x9e0638e0);
        CHECK(drawn(0, [&] { poly::draw_texmap_envmap_polygon(screen, quad, texmap, {}, table, 9); }) == 0xce3b4f24);
        CHECK(drawn(0, [&] { poly::draw_texmap_envmap_bump_polygon(screen, quad, texmap, envmap, bumpmap, table, 9); })
              == 0xadfae91b);
        CHECK(drawn(0, [&] { poly::draw_texmap_envmap_bump_polygon(screen, quad, texmap, {}, bumpmap, table, 9); }) ==
              0xce3b4f24);
        CHECK(drawn(0, [&] { poly::draw_envmap_polygon(screen, quad, envmap); }) == 0xae75b37a);
        CHECK(drawn(0, [&] { poly::draw_envmap_bump_polygon(screen, quad, envmap, bumpmap); }) == 0xf38b139f);
        // texture rows of no number: RETRO's indices wrap them to row 0
        std::array <polygon_point, 4> rows = quad;
        for (polygon_point& p : rows) {
            p.v = std::numeric_limits <float>::quiet_NaN();
        }
        CHECK(drawn(0, [&] { poly::draw_texmap_polygon(screen, rows, texmap); }) == 0x5ba7a6d3);
        CHECK(drawn(0, [&] { poly::draw_envmap_bump_polygon(screen, rows, envmap, bumpmap); }) == 0x2a114e4c);
        // environment coordinates of no number: the bump fills draw 0 there, the others throw
        for (polygon_point& p : quad) {
            p.e = std::numeric_limits <float>::quiet_NaN();
        }
        CHECK(drawn(7, [&] { poly::draw_envmap_bump_polygon(screen, quad, envmap, bumpmap); }) == 0x98c8ada0);
        CHECK(drawn(7, [&] { poly::draw_texmap_envmap_bump_polygon(screen, quad, texmap, envmap, bumpmap, table, 9); })
              == 0x98c8ada0);
        CHECK_THROWS_AS(poly::draw_envmap_polygon(screen, quad, envmap), std::out_of_range);
        CHECK_THROWS_AS(poly::draw_texmap_envmap_polygon(screen, quad, texmap, envmap, table, 9), std::out_of_range);
        quad[0].u = std::numeric_limits <float>::quiet_NaN();
        CHECK_THROWS_AS(poly::draw_texmap_polygon(screen, quad, texmap), std::out_of_range);
        CHECK_THROWS_AS(poly::draw_envmap_bump_polygon(screen, quad, envmap, bumpmap), std::out_of_range);
    }

    TEST_CASE("RETRO's walks end at the screen and jump the steps far before it") {
        using demoscene::retro_poly::polygon_point;
        namespace poly = demoscene::retro_poly;
        std::vector <std::uint8_t> texmap(256 * 256);
        for (std::size_t i = 0; i < texmap.size(); ++i) {
            texmap[i] = static_cast <std::uint8_t>(((i % 256) * 7 + (i / 256) * 3) % 32);
        }
        std::vector <std::uint8_t> screen(320 * 240, 0);
        // within the steps walked one by one, RETRO's pixels: a corner 4000 rows above the
        // screen, and a textured triangle reaching 10^9 rows below it, which RETRO walks to
        const std::array <polygon_point, 3> above{{{.x = -3000, .y = -4000}, {.x = 300, .y = 200},
                                                   {.x = 60, .y = 230}}};
        poly::draw_flat_polygon(screen, above, 5);
        CHECK(fnv1a(screen) == 0x6813fb14);
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> below{{{.x = 10, .y = 5, .u = 0, .v = 0},
                                                   {.x = 300, .y = 1e9f, .u = 255, .v = 100},
                                                   {.x = 100, .y = 1e9f, .u = 50, .v = 255}}};
        poly::draw_texmap_polygon(screen, below, texmap);
        CHECK(fnv1a(screen) == 0x6ad58dc5);
        // lines whose steps off the screen are not taken: 3 million pixels long, and one from
        // off the screen's corner
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_gfx::draw_line(screen, -1000000, 50, 2000000, 120, 3);
        demoscene::retro_gfx::draw_line(screen, -3000, -1000, 400, 300, 4);
        CHECK(fnv1a(screen) == 0x6cafd12d);
        // lines from the lowest int to the highest, whose lengths overflow an int
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_gfx::draw_line(screen, -2147483647 - 1, 100, 2147483647, 100, 9);
        CHECK(std::ranges::count(screen, std::uint8_t{9}) == 320);
        demoscene::retro_gfx::draw_line(screen, 160, -2147483647 - 1, 160, 2147483647, 8);
        CHECK(std::ranges::count(screen, std::uint8_t{8}) == 240);
        // a corner by the eye's plane, at the lowest int: the apex of a triangle 100 wide whose
        // sides, infinitely tall, stay at its x; their rows start and end there, so none is drawn
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> apex{{{.x = 150, .y = -std::numeric_limits <float>::infinity()},
                                                  {.x = 100, .y = 50}, {.x = 200, .y = 50}}};
        poly::draw_flat_polygon(screen, apex, 6);
        CHECK(std::ranges::count(screen, std::uint8_t{6}) == 0);
        // a row from 10^9 pixels left of the screen: its left end lies off the screen, so the
        // row is drawn from column 0 to its right end
        const std::array <polygon_point, 4> wide{{{.x = -1e9f, .y = 10}, {.x = 100, .y = 10},
                                                  {.x = 100, .y = 12}, {.x = -1e9f, .y = 12}}};
        poly::draw_flat_polygon(screen, wide, 7);
        CHECK(std::ranges::count(screen, std::uint8_t{7}) == 200);
        CHECK(screen[10 * 320] == 7);
        CHECK(screen[11 * 320 + 99] == 7);
        CHECK(screen[11 * 320 + 100] == 0);
        // jumps whose sums are exact, so RETRO's steps one by one give RETRO's pixels: an edge from
        // 10^4 rows above the screen, and a Gouraud row from 10^4 columns left of it whose colour
        // is (x + 10000) / 64; both reach past the screen's far end, whose last row and column
        // are drawn
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> edge{{{.x = -4900, .y = -10000}, {.x = 250, .y = 300},
                                                  {.x = 330.46875f, .y = 300}}};
        poly::draw_flat_polygon(screen, edge, 6);
        CHECK(fnv1a(screen) == 0xd4338045);
        CHECK(screen[239 * 320 + 230] == 6);
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 4> row{{{.x = -10000, .y = 100, .c = 0}, {.x = 400, .y = 100, .c = 162.5f},
                                                 {.x = 400, .y = 110, .c = 162.5f}, {.x = -10000, .y = 110, .c = 0}}};
        poly::draw_gouraud_polygon(screen, row);
        CHECK(fnv1a(screen) == 0x6d0f9425);
        CHECK(screen[100 * 320] == 156);
        CHECK(screen[100 * 320 + 47] == 156);
        CHECK(screen[100 * 320 + 48] == 157);
        CHECK(screen[109 * 320 + 319] == 161);
    }

    TEST_CASE("RETRO's shaded texture fills look a texel and its shade up in the shade table") {
        using demoscene::retro_poly::polygon_point;
        // a 4x2 square at (20, 10), the texture all 3; the table at 3·128 + s gives 100 + s
        const auto square = [](float c, float e, float w) {
            return std::array <polygon_point, 4>{{{.x = 20, .y = 10, .c = c, .u = 0, .v = 0, .e = e, .w = w},
                                                  {.x = 24, .y = 10, .c = c, .u = 4, .v = 0, .e = e, .w = w},
                                                  {.x = 24, .y = 12, .c = c, .u = 4, .v = 0, .e = e, .w = w},
                                                  {.x = 20, .y = 12, .c = c, .u = 0, .v = 0, .e = e, .w = w}}};
        };
        std::vector <std::uint8_t> texture(256 * 256, 3);
        std::vector <std::uint8_t> table(4096, 0);
        for (int s = 0; s < 128; ++s) {
            table[static_cast <std::size_t>(3 * 128 + s)] = static_cast <std::uint8_t>(100 + s);
        }
        // an environment map of e + w at (e, w), a bump map rising 1 a texel across
        std::vector <std::uint8_t> envmap(256 * 256, 0);
        std::vector <std::uint8_t> bumpmap(256 * 256, 0);
        for (std::size_t i = 0; i < envmap.size(); ++i) {
            envmap[i] = static_cast <std::uint8_t>(i % 256 + i / 256);
            bumpmap[i] = static_cast <std::uint8_t>(i % 256);
        }
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const auto row = [&screen](int y) {
            std::vector <int> pixels;
            for (int x = 19; x < 25; ++x) {
                pixels.push_back(screen[static_cast <std::size_t>(y * 320 + x)]);
            }
            return pixels;
        };
        using pixels = std::vector <int>;

        demoscene::retro_poly::draw_texmap_gouraud_polygon(screen, square(5.9f, 0, 0), texture, table);
        CHECK(row(10) == pixels{0, 105, 105, 105, 105, 0});
        CHECK(row(11) == pixels{0, 105, 105, 105, 105, 0});
        CHECK(row(12) == pixels{0, 0, 0, 0, 0, 0});

        // the shade from the map at (e, w), or the one given
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_poly::draw_texmap_envmap_polygon(screen, square(0, 20, 7.5f), texture, envmap, table, 9);
        CHECK(row(10) == pixels{0, 127, 127, 127, 127, 0});
        demoscene::retro_poly::draw_texmap_envmap_polygon(screen, square(0, 20, 7.5f), texture, {}, table, 9);
        CHECK(row(10) == pixels{0, 109, 109, 109, 109, 0});
        demoscene::retro_poly::draw_envmap_polygon(screen, square(0, 40, 2), envmap);
        CHECK(row(11) == pixels{0, 42, 42, 42, 42, 0});

        // the bump map's slope across (u stepping 1 a pixel) and down (u stepping 4 over the
        // square's 2 rows, so 2), held to the map: at u = 0 the step back reads u = 0
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_poly::draw_envmap_bump_polygon(screen, square(0, 40, 40), envmap, bumpmap);
        CHECK(row(10) == pixels{0, 83, 85, 86, 86, 0});
        CHECK(row(11) == pixels{0, 83, 85, 86, 86, 0});
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_poly::draw_texmap_envmap_bump_polygon(screen, square(0, 20, 20), texture, envmap, bumpmap,
                                                               table, 9);
        CHECK(row(10) == pixels{0, 143, 145, 146, 146, 0});
        demoscene::retro_poly::draw_texmap_envmap_bump_polygon(screen, square(0, 20, 20), texture, {}, bumpmap,
                                                               table, 9);
        CHECK(row(11) == pixels{0, 109, 109, 109, 109, 0});

        // a texel and shade past the table, either way; maps of other sizes
        std::vector <std::uint8_t> high(256 * 256, 31);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_gouraud_polygon(screen, square(200, 0, 0), high, table),
                        std::out_of_range);
        std::vector <std::uint8_t> low(256 * 256, 0);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_gouraud_polygon(screen, square(-5, 0, 0), low, table),
                        std::out_of_range);
        const std::span <const std::uint8_t> short_map = std::span(texture).first(256 * 255);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_gouraud_polygon(screen, square(0, 0, 0), short_map, table),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_envmap_polygon(screen, square(0, 0, 0), texture, short_map,
                                                                          table, 0),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_envmap_polygon(screen, square(0, 0, 0), short_map),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_envmap_bump_polygon(screen, square(0, 0, 0), envmap, short_map),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_envmap_bump_polygon(screen, square(0, 0, 0), texture,
                                                                               envmap, short_map, table, 0),
                        std::invalid_argument);
    }

    TEST_CASE("RETRO's texture fill draws what the library's drew, its coordinates held to the texture") {
        using demoscene::retro_poly::polygon_point;
        std::vector <std::uint8_t> texture(256 * 256);
        for (std::size_t v = 0; v < 256; ++v) {
            for (std::size_t u = 0; u < 256; ++u) {
                texture[v * 256 + u] = static_cast <std::uint8_t>(1 + (u + 3 * v) % 200);
            }
        }
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const std::array <polygon_point, 3> mapped{{{.x = 40.3f, .y = 20.6f, .u = 10.5f, .v = 4.2f},
                                                    {.x = 47.8f, .y = 23.1f, .u = 30.2f, .v = 8.9f},
                                                    {.x = 42.1f, .y = 27.4f, .u = 14.7f, .v = 25.3f}}};
        demoscene::retro_poly::draw_texmap_polygon(screen, mapped, texture);
        const std::vector <std::array <int, 3>> texmap{
            {40, 21, 33}, {41, 21, 32}, {42, 21, 35}, {40, 22, 42}, {41, 22, 42}, {42, 22, 45}, {43, 22, 47},
            {44, 22, 47}, {45, 22, 50}, {41, 23, 52}, {42, 23, 52}, {43, 23, 54}, {44, 23, 54}, {45, 23, 53},
            {46, 23, 56}, {41, 24, 61}, {42, 24, 61}, {43, 24, 64}, {44, 24, 63}, {45, 24, 63}, {41, 25, 71},
            {42, 25, 71}, {43, 25, 70}, {44, 25, 73}, {41, 26, 81}, {42, 26, 80}};
        CHECK(lit_pixels(screen, 320) == texmap);

        // past the texture's edges: held to 0 and 255
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> outside{{{.x = 100.2f, .y = 60.4f, .u = -20.0f, .v = 250.0f},
                                                     {.x = 106.9f, .y = 61.8f, .u = 270.0f, .v = 262.0f},
                                                     {.x = 101.6f, .y = 65.3f, .u = 120.0f, .v = -9.0f}}};
        demoscene::retro_poly::draw_texmap_polygon(screen, outside, texture);
        const std::vector <std::array <int, 3>> held{
            {100, 61, 200}, {101, 61, 71}, {102, 61, 142}, {103, 61, 12}, {104, 61, 83}, {105, 61, 154},
            {100, 62, 70}, {101, 62, 138}, {102, 62, 3}, {103, 62, 71}, {104, 62, 139}, {101, 63, 139},
            {102, 63, 199}, {101, 64, 9}};
        CHECK(lit_pixels(screen, 320) == held);

        // texel + colour on a texture of any width: with the colour 0, the 256-wide fill's pixels
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_poly::draw_gouraud_texture_polygon(screen, mapped, texture, 256);
        CHECK(lit_pixels(screen, 320) == texmap);
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_poly::draw_gouraud_texture_polygon(screen, outside, texture, 256);
        CHECK(lit_pixels(screen, 320) == held);

        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_polygon(screen, mapped, std::span(texture).first(65535)),
                        std::invalid_argument);
    }

    TEST_CASE("the Gouraud texture fill adds the colour stepped across to each texel, round 256") {
        using demoscene::retro_poly::polygon_point;
        // a 10x4 texture: 250 on its top row, its column number below
        constexpr int width = 10;
        std::vector <std::uint8_t> texture(width * 4, 0);
        for (std::size_t i = 0; i < texture.size(); ++i) {
            texture[i] = i < width ? std::uint8_t{250} : static_cast <std::uint8_t>(i % width);
        }
        std::vector <std::uint8_t> screen(320 * 200, 0);
        // the top row at colour 10: 250 + 10 is 4
        const std::array <polygon_point, 4> top{{{.x = 20, .y = 10, .c = 10, .u = 0, .v = 0},
                                                 {.x = 24, .y = 10, .c = 10, .u = 4, .v = 0},
                                                 {.x = 24, .y = 12, .c = 10, .u = 4, .v = 0},
                                                 {.x = 20, .y = 12, .c = 10, .u = 0, .v = 0}}};
        demoscene::retro_poly::draw_gouraud_texture_polygon(screen, top, texture, width);
        CHECK(std::ranges::count(screen, std::uint8_t{4}) == 8);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 200 - 8);

        // rows past the texture's: held to its last, the column plus the colour 5
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 4> below{{{.x = 20, .y = 10, .c = 5, .u = 0, .v = 30},
                                                   {.x = 24, .y = 10, .c = 5, .u = 4, .v = 30},
                                                   {.x = 24, .y = 11, .c = 5, .u = 4, .v = 30},
                                                   {.x = 20, .y = 11, .c = 5, .u = 0, .v = 30}}};
        demoscene::retro_poly::draw_gouraud_texture_polygon(screen, below, texture, width);
        const std::vector <std::array <int, 3>> columns{{20, 10, 5}, {21, 10, 6}, {22, 10, 7}, {23, 10, 8}};
        CHECK(lit_pixels(screen, 320) == columns);

        // a coordinate of the texture's width, or its height, exactly: held to its last
        // column, and row
        for (const auto& [u, v, texel] : {std::array {10, 1, 9}, std::array {3, 4, 3}}) {
            CAPTURE(u);
            CAPTURE(v);
            std::ranges::fill(screen, std::uint8_t{0});
            const auto fu = static_cast <float>(u);
            const auto fv = static_cast <float>(v);
            const std::array <polygon_point, 4> edge{{{.x = 20, .y = 10, .c = 0, .u = fu, .v = fv},
                                                      {.x = 24, .y = 10, .c = 0, .u = fu, .v = fv},
                                                      {.x = 24, .y = 11, .c = 0, .u = fu, .v = fv},
                                                      {.x = 20, .y = 11, .c = 0, .u = fu, .v = fv}}};
            demoscene::retro_poly::draw_gouraud_texture_polygon(screen, edge, texture, width);
            CHECK(std::ranges::count(screen, static_cast <std::uint8_t>(texel)) == 4);
        }

        CHECK_THROWS_AS(demoscene::retro_poly::draw_gouraud_texture_polygon(screen, top, texture, 0),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_gouraud_texture_polygon(
                            screen, top, std::span(texture).first(width - 1), width),
                        std::invalid_argument);
    }

    TEST_CASE("RETRO's glenz fill adds its colour to what is under it, as the library's did, round 256") {
        using demoscene::retro_poly::polygon_point;
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const std::array <polygon_point, 3> a{{{.x = 10.2f, .y = 10.3f}, {.x = 16.8f, .y = 11.1f},
                                               {.x = 12.4f, .y = 15.7f}}};
        const std::array <polygon_point, 3> b{{{.x = 12.6f, .y = 11.2f}, {.x = 18.1f, .y = 13.4f},
                                               {.x = 13.3f, .y = 16.9f}}};
        demoscene::retro_poly::draw_glenz_polygon(screen, a, 100);
        demoscene::retro_poly::draw_glenz_polygon(screen, b, 200);
        const std::vector <std::array <int, 3>> glenz{
            {10, 11, 100}, {11, 11, 100}, {12, 11, 100}, {13, 11, 100}, {14, 11, 100}, {15, 11, 100},
            {11, 12, 100}, {12, 12, 44}, {13, 12, 44}, {14, 12, 44}, {11, 13, 100}, {12, 13, 44},
            {13, 13, 44}, {14, 13, 200}, {15, 13, 200}, {16, 13, 200}, {17, 13, 200}, {11, 14, 100},
            {12, 14, 44}, {13, 14, 200}, {14, 14, 200}, {15, 14, 200}, {13, 15, 200}, {14, 15, 200}};
        CHECK(lit_pixels(screen, 320) == glenz);
    }

    TEST_CASE("a map is 256x256 pixels, and the error names who wanted it") {
        const std::vector <std::uint8_t> map(256 * 256, 0);
        CHECK_NOTHROW(demoscene::retro_poly::check_map_256(map, "here"));
        const std::vector <std::uint8_t> short_map(256 * 256 - 1, 0);
        const std::vector <std::uint8_t> long_map(256 * 256 + 1, 0);
        CHECK_THROWS_WITH_AS(demoscene::retro_poly::check_map_256(short_map, "here"),
                             "here: a map of other than 256x256 pixels", std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_poly::check_map_256(long_map, "there"), std::invalid_argument);
    }
}
