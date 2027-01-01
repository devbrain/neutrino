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

#include <raster/lines.hh>
#include <raster/polygon_fills.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::lib::polygon_fills") {
    TEST_CASE("RETRO's fills and line draw what the library's draw, clipped to the screen") {
        using demoscene::polygon_fills::polygon_point;
        // What the library's RETRO_DrawFlatPolygon made of a quadrilateral off the top left and a
        // triangle off the bottom right
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const std::array <polygon_point, 4> quad{{{.screen = {-6.5f, -3.2f}}, {.screen = {8.7f, -1.1f}},
                                                  {.screen = {6.2f, 5.8f}}, {.screen = {-4.1f, 4.4f}}}};
        const std::array <polygon_point, 3> corner{{{.screen = {315.5f, 235.3f}}, {.screen = {325.2f, 238.9f}},
                                                    {.screen = {318.1f, 245.7f}}}};
        demoscene::polygon_fills::draw_flat_polygon(screen, quad, 3);
        demoscene::polygon_fills::draw_flat_polygon(screen, corner, 4);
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
        const std::array <polygon_point, 3> blended{{{.screen = {100.2f, 50.5f}, .color = 10},
                                                     {.screen = {108.7f, 53.1f}, .color = 30},
                                                     {.screen = {102.4f, 56.9f}, .color = 20}}};
        demoscene::polygon_fills::draw_gouraud_polygon(screen, blended);
        const std::vector <std::array <int, 3>> gouraud{
            {100, 51, 11}, {101, 51, 13}, {102, 51, 15}, {100, 52, 13}, {101, 52, 15}, {102, 52, 17},
            {103, 52, 19}, {104, 52, 21}, {105, 52, 23}, {101, 53, 14}, {102, 53, 16}, {103, 53, 18},
            {104, 53, 20}, {105, 53, 22}, {106, 53, 24}, {107, 53, 26}, {101, 54, 16}, {102, 54, 18},
            {103, 54, 20}, {104, 54, 22}, {105, 54, 24}, {106, 54, 26}, {101, 55, 17}, {102, 55, 19},
            {103, 55, 21}, {104, 55, 23}};
        CHECK(lit_pixels(screen, 320) == gouraud);

        // Off the left edge: the colours step across the pixels not drawn too
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> left{{{.screen = {-4.3f, 30.2f}, .color = 10},
                                                  {.screen = {5.6f, 31.1f}, .color = 30},
                                                  {.screen = {-1.2f, 36.8f}, .color = 20}}};
        demoscene::polygon_fills::draw_gouraud_polygon(screen, left);
        const std::vector <std::array <int, 3>> gouraud_left{
            {0, 31, 17}, {1, 31, 19}, {2, 31, 21}, {3, 31, 23}, {4, 31, 25}, {0, 32, 18}, {1, 32, 20},
            {2, 32, 22}, {3, 32, 24}, {0, 33, 18}, {1, 33, 20}, {2, 33, 22}, {0, 34, 19}, {1, 34, 21}};
        CHECK(lit_pixels(screen, 320) == gouraud_left);

        // RETRO_DrawPhongPolygon's normals from facing the light to facing away, its colours held to
        // 5 to 14
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> shone{{{.screen = {60.5f, 20.2f}, .normal = {0, 0, -1}},
                                                   {.screen = {68.9f, 22.4f}, .normal = {0, 0, 1}},
                                                   {.screen = {61.3f, 26.8f}, .normal = {1, 0, 0}}}};
        const demoscene::polygon_fills::light_point light{.direction = {0, 0, -1}, .length = 1, .base_color = 5,
                                                          .shade_count = 10};
        demoscene::polygon_fills::draw_phong_polygon(screen, shone, light);
        const std::vector <std::array <int, 3>> phong{
            {60, 21, 14}, {61, 21, 14}, {62, 21, 14}, {63, 21, 14}, {60, 22, 14}, {61, 22, 13}, {62, 22, 12},
            {63, 22, 8}, {64, 22, 5}, {65, 22, 5}, {66, 22, 5}, {67, 22, 5}, {60, 23, 12}, {61, 23, 11},
            {62, 23, 8}, {63, 23, 5}, {64, 23, 5}, {65, 23, 5}, {66, 23, 5}, {60, 24, 10}, {61, 24, 8},
            {62, 24, 5}, {63, 24, 5}, {64, 24, 5}, {61, 25, 8}, {62, 25, 5}};
        CHECK(lit_pixels(screen, 320) == phong);

        // Every normal facing the light: base_color + shade_count, held to the colour below it
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> facing{{{.screen = {80.2f, 30.1f}, .normal = {0, 0, -1}},
                                                    {.screen = {86.7f, 31.4f}, .normal = {0, 0, -1}},
                                                    {.screen = {81.3f, 35.9f}, .normal = {0, 0, -1}}}};
        demoscene::polygon_fills::draw_phong_polygon(screen, facing, light);
        CHECK(std::ranges::count(screen, std::uint8_t{14}) == 18);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 240 - 18);

        // On the VGA's 200 rows: what the library drew on its 240, less the rows past 199
        std::vector <std::uint8_t> vga(320 * 200, 0);
        const std::array <polygon_point, 3> low{{{.screen = {10.5f, 196.2f}, .color = 7},
                                                 {.screen = {14.8f, 197.1f}, .color = 9},
                                                 {.screen = {11.2f, 203.9f}, .color = 8}}};
        demoscene::polygon_fills::draw_gouraud_polygon(vga, low);
        const std::vector <std::array <int, 3>> clipped{
            {10, 197, 7}, {11, 197, 7}, {12, 197, 8}, {13, 197, 8}, {10, 198, 7}, {11, 198, 7}, {12, 198, 8},
            {13, 198, 8}, {10, 199, 7}, {11, 199, 7}, {12, 199, 8}};
        CHECK(lit_pixels(vga, 320) == clipped);

        // RETRO_DrawLine on the top row, off the left, off the bottom right, a point, and drawn
        // backwards
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::draw_line(screen, 100, 0, 104, 1, 6);
        demoscene::draw_line(screen, -3, 5, 4, 7, 2);
        demoscene::draw_line(screen, 318, 230, 322, 245, 3);
        demoscene::draw_line(screen, 50, 50, 50, 50, 4);
        demoscene::draw_line(screen, 30, 12, 26, 10, 5);
        const std::vector <std::array <int, 3>> lines{
            {100, 0, 6}, {101, 0, 6}, {102, 0, 6}, {103, 1, 6}, {104, 1, 6}, {0, 6, 2}, {1, 6, 2}, {2, 6, 2},
            {3, 7, 2}, {4, 7, 2}, {26, 10, 5}, {27, 11, 5}, {28, 11, 5}, {29, 12, 5}, {30, 12, 5}, {50, 50, 4},
            {318, 230, 3}, {318, 231, 3}, {318, 232, 3}, {318, 233, 3}, {319, 234, 3}, {319, 235, 3},
            {319, 236, 3}};
        CHECK(lit_pixels(screen, 320) == lines);
    }

    TEST_CASE("RETRO's shaded texture fills draw what RETRO's draw where every coordinate varies") {
        using demoscene::polygon_fills::polygon_point;
        std::vector <std::uint8_t> texture(256 * 256);
        std::vector <std::uint8_t> environment_map(256 * 256);
        std::vector <std::uint8_t> bump_map(256 * 256);
        for (std::size_t i = 0; i < texture.size(); ++i) {
            const std::size_t u = i % 256;
            const std::size_t v = i / 256;
            texture[i] = static_cast <std::uint8_t>((u * 7 + v * 3) % 32);
            environment_map[i] = static_cast <std::uint8_t>((u + 2 * v) % 256);
            bump_map[i] = static_cast <std::uint8_t>((u * 3 + v * 5) % 256);
        }
        std::vector <std::uint8_t> table(4096);
        for (std::size_t i = 0; i < table.size(); ++i) {
            table[i] = static_cast <std::uint8_t>((i * 37 + i / 128) % 256);
        }
        // a quad leaning both ways
        std::array <polygon_point, 4> quad{{
            {.screen = {30, 20}, .color = 10, .uv = {5, 9}, .environment = {12, 40}},
            {.screen = {150, 35}, .color = 90, .uv = {200, 30}, .environment = {230, 60}},
            {.screen = {170, 140}, .color = 120, .uv = {180, 250}, .environment = {200, 220}},
            {.screen = {40, 120}, .color = 30, .uv = {20, 190}, .environment = {25, 180}},
        }};
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const auto drawn = [&screen](std::uint8_t under, const auto& fill) {
            std::ranges::fill(screen, under);
            fill();
            return fnv1a(screen);
        };
        namespace poly = demoscene::polygon_fills;
        CHECK(drawn(0, [&] { poly::draw_textured_shaded_polygon(screen, quad, texture, table); }) == 0xc8df8e16);
        CHECK(drawn(0,
                    [&] { poly::draw_textured_environment_polygon(screen, quad, texture, environment_map,
                                                                  table, 9); }) ==
              0x9e0638e0);
        CHECK(drawn(0, [&] { poly::draw_textured_environment_polygon(screen, quad, texture, {}, table, 9); })
              == 0xce3b4f24);
        CHECK(drawn(0,
                    [&] { poly::draw_textured_environment_bump_polygon(screen, quad, texture, environment_map, bump_map,
                                                                       table, 9); })
              == 0xadfae91b);
        CHECK(drawn(0,
                    [&] { poly::draw_textured_environment_bump_polygon(screen, quad, texture, {}, bump_map,
                                                                       table, 9); }) ==
              0xce3b4f24);
        CHECK(drawn(0, [&] { poly::draw_environment_polygon(screen, quad, environment_map); }) == 0xae75b37a);
        CHECK(drawn(0, [&] { poly::draw_environment_bump_polygon(screen, quad, environment_map, bump_map); })
              == 0xf38b139f);
        // texture rows of no number: RETRO's indices wrap them to row 0
        std::array <polygon_point, 4> rows = quad;
        for (polygon_point& p : rows) {
            p.uv.y = std::numeric_limits <float>::quiet_NaN();
        }
        CHECK(drawn(0, [&] { poly::draw_textured_polygon(screen, rows, texture); }) == 0x5ba7a6d3);
        CHECK(drawn(0, [&] { poly::draw_environment_bump_polygon(screen, rows, environment_map, bump_map); })
              == 0x2a114e4c);
        // environment coordinates of no number: the bump fills draw 0 there, the others throw
        for (polygon_point& p : quad) {
            p.environment.x = std::numeric_limits <float>::quiet_NaN();
        }
        CHECK(drawn(7, [&] { poly::draw_environment_bump_polygon(screen, quad, environment_map, bump_map); })
              == 0x98c8ada0);
        CHECK(drawn(7,
                    [&] { poly::draw_textured_environment_bump_polygon(screen, quad, texture, environment_map, bump_map,
                                                                       table, 9); })
              == 0x98c8ada0);
        CHECK_THROWS_AS(poly::draw_environment_polygon(screen, quad, environment_map), std::out_of_range);
        CHECK_THROWS_AS(poly::draw_textured_environment_polygon(screen, quad, texture, environment_map, table, 9),
                        std::out_of_range);
        quad[0].uv.x = std::numeric_limits <float>::quiet_NaN();
        CHECK_THROWS_AS(poly::draw_textured_polygon(screen, quad, texture), std::out_of_range);
        CHECK_THROWS_AS(poly::draw_environment_bump_polygon(screen, quad, environment_map, bump_map),
                        std::out_of_range);
    }

    TEST_CASE("RETRO's walks end at the screen and jump the steps far before it") {
        using demoscene::polygon_fills::polygon_point;
        namespace poly = demoscene::polygon_fills;
        std::vector <std::uint8_t> texture(256 * 256);
        for (std::size_t i = 0; i < texture.size(); ++i) {
            texture[i] = static_cast <std::uint8_t>(((i % 256) * 7 + (i / 256) * 3) % 32);
        }
        std::vector <std::uint8_t> screen(320 * 240, 0);
        // within the steps walked one by one, RETRO's pixels: a corner 4000 rows above the
        // screen, and a textured triangle reaching 10^9 rows below it, which RETRO walks to
        const std::array <polygon_point, 3> above{{{.screen = {-3000, -4000}}, {.screen = {300, 200}},
                                                   {.screen = {60, 230}}}};
        poly::draw_flat_polygon(screen, above, 5);
        CHECK(fnv1a(screen) == 0x6813fb14);
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> below{{{.screen = {10, 5}, .uv = {0, 0}},
                                                   {.screen = {300, 1e9f}, .uv = {255, 100}},
                                                   {.screen = {100, 1e9f}, .uv = {50, 255}}}};
        poly::draw_textured_polygon(screen, below, texture);
        CHECK(fnv1a(screen) == 0x6ad58dc5);
        // lines whose steps off the screen are not taken: 3 million pixels long, and one from
        // off the screen's corner
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::draw_line(screen, -1000000, 50, 2000000, 120, 3);
        demoscene::draw_line(screen, -3000, -1000, 400, 300, 4);
        CHECK(fnv1a(screen) == 0x6cafd12d);
        // lines from the lowest int to the highest, whose lengths overflow an int
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::draw_line(screen, -2147483647 - 1, 100, 2147483647, 100, 9);
        CHECK(std::ranges::count(screen, std::uint8_t{9}) == 320);
        demoscene::draw_line(screen, 160, -2147483647 - 1, 160, 2147483647, 8);
        CHECK(std::ranges::count(screen, std::uint8_t{8}) == 240);
        // a corner by the eye's plane, at the lowest int: the apex of a triangle 100 wide whose
        // sides, infinitely tall, stay at its x; their rows start and end there, so none is drawn
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> apex{{{.screen = {150, -std::numeric_limits <float>::infinity()}},
                                                  {.screen = {100, 50}}, {.screen = {200, 50}}}};
        poly::draw_flat_polygon(screen, apex, 6);
        CHECK(std::ranges::count(screen, std::uint8_t{6}) == 0);
        // a row from 10^9 pixels left of the screen: its left end lies off the screen, so the
        // row is drawn from column 0 to its right end
        const std::array <polygon_point, 4> wide{{{.screen = {-1e9f, 10}}, {.screen = {100, 10}},
                                                  {.screen = {100, 12}}, {.screen = {-1e9f, 12}}}};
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
        const std::array <polygon_point, 3> edge{{{.screen = {-4900, -10000}}, {.screen = {250, 300}},
                                                  {.screen = {330.46875f, 300}}}};
        poly::draw_flat_polygon(screen, edge, 6);
        CHECK(fnv1a(screen) == 0xd4338045);
        CHECK(screen[239 * 320 + 230] == 6);
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 4> row{{{.screen = {-10000, 100}, .color = 0},
                                                 {.screen = {400, 100}, .color = 162.5f},
                                                 {.screen = {400, 110}, .color = 162.5f},
                                                 {.screen = {-10000, 110}, .color = 0}}};
        poly::draw_gouraud_polygon(screen, row);
        CHECK(fnv1a(screen) == 0x6d0f9425);
        CHECK(screen[100 * 320] == 156);
        CHECK(screen[100 * 320 + 47] == 156);
        CHECK(screen[100 * 320 + 48] == 157);
        CHECK(screen[109 * 320 + 319] == 161);
    }

    TEST_CASE("RETRO's jumps over the steps far before the screen carry the texture, environment and normal") {
        using demoscene::polygon_fills::polygon_point;
        namespace poly = demoscene::polygon_fills;
        std::vector <std::uint8_t> map(256 * 256);
        for (std::size_t i = 0; i < map.size(); ++i) {
            map[i] = static_cast <std::uint8_t>(((i % 256) * 7 + (i / 256) * 3) % 32 + 1);
        }
        const poly::light_point light{.direction = {1, 0, 0}, .length = 1, .base_color = 10, .shade_count = 100};
        // Each value steps by 1/64 a row or a column, so a jump and the steps one by one sum to the
        // same floats: a polygon starting 10^4 rows or columns off the screen, whose walk jumps,
        // draws what the same polygon starting 4000 off it draws, walked step by step.
        constexpr float end = (300 + 10000) / 64.f;
        const auto tall = [](float top) {   // rows from top to 300, columns 20 to 276
            const float v = (top + 10000) / 64;
            return std::array <polygon_point, 4>{{
                {.screen = {20, top}, .uv = {0, v}, .environment = {0, v}, .normal = {top / 64, 0, 1}},
                {.screen = {276, top}, .uv = {256, v}, .environment = {256, v}, .normal = {top / 64, 0, 1}},
                {.screen = {276, 300}, .uv = {256, end}, .environment = {256, end}, .normal = {300 / 64.f, 0, 1}},
                {.screen = {20, 300}, .uv = {0, end}, .environment = {0, end}, .normal = {300 / 64.f, 0, 1}}}};
        };
        const auto wide = [](float left) {   // columns from left to 300, rows 100 to 110
            const float u = (left + 10000) / 64;
            return std::array <polygon_point, 4>{{
                {.screen = {left, 100}, .uv = {u, 5}, .environment = {u, 5}, .normal = {left / 64, 0, 1}},
                {.screen = {300, 100}, .uv = {end, 5}, .environment = {end, 5}, .normal = {300 / 64.f, 0, 1}},
                {.screen = {300, 110}, .uv = {end, 5}, .environment = {end, 5}, .normal = {300 / 64.f, 0, 1}},
                {.screen = {left, 110}, .uv = {u, 5}, .environment = {u, 5}, .normal = {left / 64, 0, 1}}}};
        };
        const auto drawn = [&](const std::array <polygon_point, 4>& polygon, int fill) {
            std::vector <std::uint8_t> screen(320 * 240, 0);
            if (fill == 0) {
                poly::draw_textured_polygon(screen, polygon, map);
            } else if (fill == 1) {
                poly::draw_environment_polygon(screen, polygon, map);
            } else {
                poly::draw_phong_polygon(screen, polygon, light);
            }
            return screen;
        };
        for (int fill = 0; fill < 3; ++fill) {
            CAPTURE(fill);
            const std::vector <std::uint8_t> down = drawn(tall(-10000), fill);
            CHECK(down == drawn(tall(-4000), fill));
            CHECK(std::ranges::count(down, std::uint8_t{0}) == 320 * 240 - 256 * 240);
            const std::vector <std::uint8_t> across = drawn(wide(-10000), fill);
            CHECK(across == drawn(wide(-4000), fill));
            CHECK(std::ranges::count(across, std::uint8_t{0}) == 320 * 240 - 300 * 10);
        }
        // the first visible pixels: the texel at u 0, v 156.25 and at u 156.25, v 5; the shade of
        // a normal (0, 0, 1) and of one (4.671875, 0, 1), a step short of the far end's
        CHECK(drawn(tall(-10000), 0)[20] == map[156 * 256]);
        CHECK(drawn(wide(-10000), 0)[100 * 320] == map[5 * 256 + 156]);
        CHECK(drawn(tall(-10000), 2)[20] == 10);
        CHECK(drawn(wide(-10000), 2)[100 * 320 + 299] == 107);
    }

    TEST_CASE("RETRO's shaded texture fills look a texel and its shade up in the shade table") {
        using demoscene::polygon_fills::polygon_point;
        // a 4x2 square at (20, 10), the texture all 3; the table at 3·128 + s gives 100 + s
        const auto square = [](float c, float e, float w) {
            return std::array <polygon_point, 4>{{{.screen = {20, 10}, .color = c, .uv = {0, 0}, .environment = {e, w}},
                                                  {.screen = {24, 10}, .color = c, .uv = {4, 0}, .environment = {e, w}},
                                                  {.screen = {24, 12}, .color = c, .uv = {4, 0}, .environment = {e, w}},
                                                  {.screen = {20, 12}, .color = c, .uv = {0, 0},
                                                   .environment = {e, w}}}};
        };
        std::vector <std::uint8_t> texture(256 * 256, 3);
        std::vector <std::uint8_t> table(4096, 0);
        for (int s = 0; s < 128; ++s) {
            table[static_cast <std::size_t>(3 * 128 + s)] = static_cast <std::uint8_t>(100 + s);
        }
        // an environment map of e + w at (e, w), a bump map rising 1 a texel across
        std::vector <std::uint8_t> environment_map(256 * 256, 0);
        std::vector <std::uint8_t> bump_map(256 * 256, 0);
        for (std::size_t i = 0; i < environment_map.size(); ++i) {
            environment_map[i] = static_cast <std::uint8_t>(i % 256 + i / 256);
            bump_map[i] = static_cast <std::uint8_t>(i % 256);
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

        demoscene::polygon_fills::draw_textured_shaded_polygon(screen, square(5.9f, 0, 0), texture, table);
        CHECK(row(10) == pixels{0, 105, 105, 105, 105, 0});
        CHECK(row(11) == pixels{0, 105, 105, 105, 105, 0});
        CHECK(row(12) == pixels{0, 0, 0, 0, 0, 0});

        // the shade from the map at (e, w), or the one given
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::polygon_fills::draw_textured_environment_polygon(screen, square(0, 20, 7.5f), texture,
                                                                    environment_map, table, 9);
        CHECK(row(10) == pixels{0, 127, 127, 127, 127, 0});
        demoscene::polygon_fills::draw_textured_environment_polygon(screen, square(0, 20, 7.5f), texture, {}, table, 9);
        CHECK(row(10) == pixels{0, 109, 109, 109, 109, 0});
        demoscene::polygon_fills::draw_environment_polygon(screen, square(0, 40, 2), environment_map);
        CHECK(row(11) == pixels{0, 42, 42, 42, 42, 0});

        // the bump map's slope across (u stepping 1 a pixel) and down (u stepping 4 over the
        // square's 2 rows, so 2), held to the map: at u = 0 the step back reads u = 0
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::polygon_fills::draw_environment_bump_polygon(screen, square(0, 40, 40), environment_map, bump_map);
        CHECK(row(10) == pixels{0, 83, 85, 86, 86, 0});
        CHECK(row(11) == pixels{0, 83, 85, 86, 86, 0});
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::polygon_fills::draw_textured_environment_bump_polygon(screen, square(0, 20, 20), texture,
                                                                         environment_map, bump_map,
                                                                         table, 9);
        CHECK(row(10) == pixels{0, 143, 145, 146, 146, 0});
        demoscene::polygon_fills::draw_textured_environment_bump_polygon(screen, square(0, 20, 20), texture,
                                                                         {}, bump_map,
                                                                         table, 9);
        CHECK(row(11) == pixels{0, 109, 109, 109, 109, 0});

        // a texel and shade past the table, either way; maps of other sizes
        std::vector <std::uint8_t> high(256 * 256, 31);
        CHECK_THROWS_AS(demoscene::polygon_fills::draw_textured_shaded_polygon(screen, square(200, 0, 0), high, table),
                        std::out_of_range);
        std::vector <std::uint8_t> low(256 * 256, 0);
        CHECK_THROWS_AS(demoscene::polygon_fills::draw_textured_shaded_polygon(screen, square(-5, 0, 0), low, table),
                        std::out_of_range);
        const std::span <const std::uint8_t> short_map = std::span(texture).first(256 * 255);
        CHECK_THROWS_AS(demoscene::polygon_fills::draw_textured_shaded_polygon(screen, square(0, 0, 0),
                                                                               short_map, table),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::polygon_fills::draw_textured_environment_polygon(screen, square(0, 0, 0),
                                                                                    texture, short_map,
                                                                                    table, 0),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::polygon_fills::draw_environment_polygon(screen, square(0, 0, 0), short_map),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::polygon_fills::draw_environment_bump_polygon(screen, square(0, 0, 0),
                                                                                environment_map, short_map),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::polygon_fills::draw_textured_environment_bump_polygon(
                            screen, square(0, 0, 0), texture, environment_map, short_map, table, 0),
                        std::invalid_argument);
    }

    TEST_CASE("RETRO's texture fill draws what the library's drew, its coordinates held to the texture") {
        using demoscene::polygon_fills::polygon_point;
        std::vector <std::uint8_t> texture(256 * 256);
        for (std::size_t v = 0; v < 256; ++v) {
            for (std::size_t u = 0; u < 256; ++u) {
                texture[v * 256 + u] = static_cast <std::uint8_t>(1 + (u + 3 * v) % 200);
            }
        }
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const std::array <polygon_point, 3> mapped{{{.screen = {40.3f, 20.6f}, .uv = {10.5f, 4.2f}},
                                                    {.screen = {47.8f, 23.1f}, .uv = {30.2f, 8.9f}},
                                                    {.screen = {42.1f, 27.4f}, .uv = {14.7f, 25.3f}}}};
        demoscene::polygon_fills::draw_textured_polygon(screen, mapped, texture);
        const std::vector <std::array <int, 3>> textured{
            {40, 21, 33}, {41, 21, 32}, {42, 21, 35}, {40, 22, 42}, {41, 22, 42}, {42, 22, 45}, {43, 22, 47},
            {44, 22, 47}, {45, 22, 50}, {41, 23, 52}, {42, 23, 52}, {43, 23, 54}, {44, 23, 54}, {45, 23, 53},
            {46, 23, 56}, {41, 24, 61}, {42, 24, 61}, {43, 24, 64}, {44, 24, 63}, {45, 24, 63}, {41, 25, 71},
            {42, 25, 71}, {43, 25, 70}, {44, 25, 73}, {41, 26, 81}, {42, 26, 80}};
        CHECK(lit_pixels(screen, 320) == textured);

        // past the texture's edges: held to 0 and 255
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> outside{{{.screen = {100.2f, 60.4f}, .uv = {-20.0f, 250.0f}},
                                                     {.screen = {106.9f, 61.8f}, .uv = {270.0f, 262.0f}},
                                                     {.screen = {101.6f, 65.3f}, .uv = {120.0f, -9.0f}}}};
        demoscene::polygon_fills::draw_textured_polygon(screen, outside, texture);
        const std::vector <std::array <int, 3>> held{
            {100, 61, 200}, {101, 61, 71}, {102, 61, 142}, {103, 61, 12}, {104, 61, 83}, {105, 61, 154},
            {100, 62, 70}, {101, 62, 138}, {102, 62, 3}, {103, 62, 71}, {104, 62, 139}, {101, 63, 139},
            {102, 63, 199}, {101, 64, 9}};
        CHECK(lit_pixels(screen, 320) == held);

        // texel + colour on a texture of any width: with the colour 0, the 256-wide fill's pixels
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::polygon_fills::draw_gouraud_textured_polygon(screen, mapped, texture, 256);
        CHECK(lit_pixels(screen, 320) == textured);
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::polygon_fills::draw_gouraud_textured_polygon(screen, outside, texture, 256);
        CHECK(lit_pixels(screen, 320) == held);

        CHECK_THROWS_AS(demoscene::polygon_fills::draw_textured_polygon(screen, mapped,
                                                                        std::span(texture).first(65535)),
                        std::invalid_argument);
    }

    TEST_CASE("the Gouraud texture fill adds the colour stepped across to each texel, round 256") {
        using demoscene::polygon_fills::polygon_point;
        // a 10x4 texture: 250 on its top row, its column number below
        constexpr int width = 10;
        std::vector <std::uint8_t> texture(width * 4, 0);
        for (std::size_t i = 0; i < texture.size(); ++i) {
            texture[i] = i < width ? std::uint8_t{250} : static_cast <std::uint8_t>(i % width);
        }
        std::vector <std::uint8_t> screen(320 * 200, 0);
        // the top row at colour 10: 250 + 10 is 4
        const std::array <polygon_point, 4> top{{{.screen = {20, 10}, .color = 10, .uv = {0, 0}},
                                                 {.screen = {24, 10}, .color = 10, .uv = {4, 0}},
                                                 {.screen = {24, 12}, .color = 10, .uv = {4, 0}},
                                                 {.screen = {20, 12}, .color = 10, .uv = {0, 0}}}};
        demoscene::polygon_fills::draw_gouraud_textured_polygon(screen, top, texture, width);
        CHECK(std::ranges::count(screen, std::uint8_t{4}) == 8);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 200 - 8);

        // rows past the texture's: held to its last, the column plus the colour 5
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 4> below{{{.screen = {20, 10}, .color = 5, .uv = {0, 30}},
                                                   {.screen = {24, 10}, .color = 5, .uv = {4, 30}},
                                                   {.screen = {24, 11}, .color = 5, .uv = {4, 30}},
                                                   {.screen = {20, 11}, .color = 5, .uv = {0, 30}}}};
        demoscene::polygon_fills::draw_gouraud_textured_polygon(screen, below, texture, width);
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
            const std::array <polygon_point, 4> edge{{{.screen = {20, 10}, .color = 0, .uv = {fu, fv}},
                                                      {.screen = {24, 10}, .color = 0, .uv = {fu, fv}},
                                                      {.screen = {24, 11}, .color = 0, .uv = {fu, fv}},
                                                      {.screen = {20, 11}, .color = 0, .uv = {fu, fv}}}};
            demoscene::polygon_fills::draw_gouraud_textured_polygon(screen, edge, texture, width);
            CHECK(std::ranges::count(screen, static_cast <std::uint8_t>(texel)) == 4);
        }

        CHECK_THROWS_AS(demoscene::polygon_fills::draw_gouraud_textured_polygon(screen, top, texture, 0),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::polygon_fills::draw_gouraud_textured_polygon(
                            screen, top, std::span(texture).first(width - 1), width),
                        std::invalid_argument);
    }

    TEST_CASE("RETRO's glenz fill adds its colour to what is under it, as the library's did, round 256") {
        using demoscene::polygon_fills::polygon_point;
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const std::array <polygon_point, 3> a{{{.screen = {10.2f, 10.3f}}, {.screen = {16.8f, 11.1f}},
                                               {.screen = {12.4f, 15.7f}}}};
        const std::array <polygon_point, 3> b{{{.screen = {12.6f, 11.2f}}, {.screen = {18.1f, 13.4f}},
                                               {.screen = {13.3f, 16.9f}}}};
        demoscene::polygon_fills::draw_glenz_polygon(screen, a, 100);
        demoscene::polygon_fills::draw_glenz_polygon(screen, b, 200);
        const std::vector <std::array <int, 3>> glenz{
            {10, 11, 100}, {11, 11, 100}, {12, 11, 100}, {13, 11, 100}, {14, 11, 100}, {15, 11, 100},
            {11, 12, 100}, {12, 12, 44}, {13, 12, 44}, {14, 12, 44}, {11, 13, 100}, {12, 13, 44},
            {13, 13, 44}, {14, 13, 200}, {15, 13, 200}, {16, 13, 200}, {17, 13, 200}, {11, 14, 100},
            {12, 14, 44}, {13, 14, 200}, {14, 14, 200}, {15, 14, 200}, {13, 15, 200}, {14, 15, 200}};
        CHECK(lit_pixels(screen, 320) == glenz);
    }

    TEST_CASE("a map is 256x256 pixels, and the error names who wanted it") {
        const std::vector <std::uint8_t> map(256 * 256, 0);
        CHECK_NOTHROW(demoscene::polygon_fills::check_map_256(map, "here"));
        const std::vector <std::uint8_t> short_map(256 * 256 - 1, 0);
        const std::vector <std::uint8_t> long_map(256 * 256 + 1, 0);
        CHECK_THROWS_WITH_AS(demoscene::polygon_fills::check_map_256(short_map, "here"),
                             "here: a map of other than 256x256 pixels", std::invalid_argument);
        CHECK_THROWS_AS(demoscene::polygon_fills::check_map_256(long_map, "there"), std::invalid_argument);
    }
}
