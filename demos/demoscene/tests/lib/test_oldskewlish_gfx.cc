//
// Pierre-Jean Turpeau's framework: its discs, outlines, sprites, images, palettes and gradients,
// against what the framework drew.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <stdexcept>
#include <vector>

#include <oldskewlish_gfx.hh>
#include <screen/display.hh>
#include <screen/screen.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

// The colours 0xRRGGBB values name.
std::vector <neutrino::color> colors(std::initializer_list <std::uint32_t> rgb) {
    std::vector <neutrino::color> named;
    for (const std::uint32_t v : rgb) {
        named.push_back(demoscene::oldskewlish_gfx::to_color(v));
    }
    return named;
}

} // namespace

TEST_SUITE("demoscene::lib::oldskewlish_gfx") {
    namespace gfx = demoscene::oldskewlish_gfx;

    // The expected pixels are what the framework's own functions drew on the same calls
    TEST_CASE("Turpeau's discs and outlines draw what his framework draws, clipped to the screen") {
        std::vector <std::uint8_t> screen(320 * 200, 0);
        gfx::draw_circle(screen, 3, 0, 3, 5);       // the middle row is not drawn on row 0
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {0, 1, 5}, {1, 1, 5}, {2, 1, 5}, {3, 1, 5}, {4, 1, 5}, {5, 1, 5}, {6, 1, 5}, {2, 2, 5}, {3, 2, 5},
            {4, 2, 5}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle(screen, 318, 198, 3, 6);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {317, 196, 6}, {318, 196, 6}, {319, 196, 6}, {315, 197, 6}, {316, 197, 6}, {317, 197, 6},
            {318, 197, 6}, {319, 197, 6}, {315, 198, 6}, {316, 198, 6}, {317, 198, 6}, {318, 198, 6},
            {319, 198, 6}, {315, 199, 6}, {316, 199, 6}, {317, 199, 6}, {318, 199, 6}, {319, 199, 6}});
        std::ranges::fill(screen, std::uint8_t{0});
        std::fill_n(screen.begin() + 50 * 320 + 40, 10, std::uint8_t{250});
        gfx::add_circle(screen, 45, 50, 2, 9, 252);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {43, 49, 9}, {44, 49, 9}, {45, 49, 9}, {46, 49, 9}, {47, 49, 9}, {40, 50, 250}, {41, 50, 250},
            {42, 50, 250}, {43, 50, 252}, {44, 50, 252}, {45, 50, 252}, {46, 50, 252}, {47, 50, 252},
            {48, 50, 250}, {49, 50, 250}, {43, 51, 9}, {44, 51, 9}, {45, 51, 9}, {46, 51, 9}, {47, 51, 9}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle_outline(screen, 1, 2, 4, 7);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {4, 0, 7}, {5, 1, 7}, {5, 2, 7}, {5, 3, 7}, {4, 4, 7}, {3, 5, 7}, {0, 6, 7}, {1, 6, 7}, {2, 6, 7}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle(screen, 100, 201, 3, 4);   // centred below the screen: its top rows only
        gfx::add_circle(screen, 10, 202, 4, 9, 255);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {9, 199, 9}, {10, 199, 9}, {11, 199, 9}, {99, 199, 4}, {100, 199, 4}, {101, 199, 4}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle(screen, -10, 50, 3, 1);
        gfx::draw_circle(screen, 330, 50, 3, 1);
        gfx::add_circle(screen, 160, -10, 3, 1, 255);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 200);
    }

    TEST_CASE("Turpeau's sprites, images and palettes are his framework's") {
        const gfx::image brush = gfx::quadratic_sprite(24, 24, 32, 0, 0);
        REQUIRE(brush.pixels.size() == 24u * 24u);
        CHECK(brush.pixels[12 * 24 + 12] == 32);
        CHECK(std::vector <std::uint8_t>(brush.pixels.begin() + 12 * 24, brush.pixels.begin() + 13 * 24) ==
              std::vector <std::uint8_t>{0, 2, 5, 8, 10, 13, 16, 18, 21, 24, 26, 29, 32, 29, 26, 24, 21, 18, 16, 13,
                                         10, 8, 5, 2});
        CHECK(std::vector <std::uint8_t>(brush.pixels.begin() + 5 * 24, brush.pixels.begin() + 6 * 24) ==
              std::vector <std::uint8_t>{0, 0, 0, 1, 3, 5, 7, 9, 10, 11, 12, 13, 13, 13, 12, 11, 10, 9, 7, 5, 3, 1, 0,
                                         0});
        int sum = 0;
        for (const std::uint8_t p : brush.pixels) {
            sum += p;
        }
        CHECK(sum == 4632);
        const gfx::image smoothed = gfx::quadratic_sprite(6, 4, 40, 1, 1);
        CHECK(smoothed.pixels == std::vector <std::uint8_t>{0, 0, 0, 0, 0, 0, 0, 0, 40, 40, 40, 0,
                                                            0, 0, 40, 40, 40, 0, 0, 0, 40, 40, 40, 0});

        std::vector <std::uint8_t> screen(320 * 200, 0);
        std::fill_n(screen.begin() + 315, 5, std::uint8_t{200});
        std::fill_n(screen.begin() + 320 + 315, 5, std::uint8_t{200});
        gfx::add_image(screen, smoothed, 316, -2, 230);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {315, 0, 200}, {316, 0, 200}, {317, 0, 200}, {318, 0, 230}, {319, 0, 230}, {315, 1, 200},
            {316, 1, 200}, {317, 1, 200}, {318, 1, 230}, {319, 1, 230}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_image(screen, smoothed, -3, 197);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {0, 198, 40}, {1, 198, 40}, {0, 199, 40}, {1, 199, 40}});

        const auto f = [](double v) { return static_cast <float>(v); };
        const auto lighting = gfx::lighting_gradient(0, 255, {f(0.05), f(0.05), f(0.05)}, {f(0.8), f(0.2), f(0.2)},
                                                     {f(0.9), f(0.9), f(0.9)}, 20);
        const auto trig = gfx::trigonometric_gradient(0, 255, {{{f(0.5), f(0.5), f(0.5)}, {f(0.5), f(0.5), f(0.5)},
                                                                {f(1.0), f(1.0), f(0.5)}, {f(0.0), f(0.9), f(0.3)}}});
        REQUIRE(lighting.size() == 256u);
        REQUIRE(trig.size() == 256u);
        std::vector <neutrino::color> lit_every_17;
        std::vector <neutrino::color> trig_every_17;
        for (std::size_t i = 0; i < 256; i += 17) {
            lit_every_17.push_back(lighting[i]);
            trig_every_17.push_back(trig[i]);
        }
        CHECK(lit_every_17 == colors({
            0x0c0c0c, 0x221212, 0x371717, 0x4b1c1c, 0x5f2121, 0x722626, 0x842a2a, 0x952e2e, 0xa43333, 0xb53939,
            0xca4545, 0xec6060, 0xff9191, 0xffd2d2, 0xffffff, 0xffffff}));
        CHECK(trig_every_17 == colors({
            0xffe658, 0xf3fc3f, 0xd4fc2a, 0xa6e618, 0x72bf0b, 0x3f8c02, 0x185800, 0x022a02, 0x020b0b, 0x180018,
            0x3f0b2a, 0x722a3f, 0xa65858, 0xd48c72, 0xf3bf8c, 0xffe6a6}));
    }

    TEST_CASE("a one-entry gradient takes its start, and components past a byte wrap as on x86") {
        const auto f = [](double v) { return static_cast <float>(v); };
        // t = 0: d = 0, so only the ambient light: 0.2·255 = 51, 0.4·255 = 102, 0.6·255 = 153
        CHECK(gfx::lighting_gradient(7, 7, {f(0.2), f(0.4), f(0.6)}, {1, 1, 1}, {1, 1, 1}, 4) == colors({0x336699}));
        // -0.5·255 = -127.5 → -127 → 0x81; cos 0 = 1: 1.5·255 = 382.5 → 382 → 0x7e; 0.25·255 → 63
        CHECK(gfx::trigonometric_gradient(3, 3, {{{f(-0.5), f(0.5), f(0.25)}, {0, 1, 0}, {0, 0, 0}, {0, 0, 0}}}) ==
              colors({0x817e3f}));
    }

    TEST_CASE("IntLerp works in floats and drops the fraction; the linear gradient and fade lerp each byte") {
        CHECK(gfx::int_lerp(10, 20, 0.5f) == 15);
        CHECK(gfx::int_lerp(20, 10, 0.25f) == 17);              // 17.5
        CHECK(gfx::int_lerp(0, 3, 0.999f) == 2);
        // 0 to white over 0..255 steps by one exactly: the greys
        const std::vector <neutrino::color> greys = gfx::linear_gradient(0, 0, 255, 0xffffff);
        REQUIRE(greys.size() == 256u);
        for (std::size_t i = 0; i < greys.size(); ++i) {
            CAPTURE(i);
            const auto v = static_cast <std::uint8_t>(i);
            CHECK(greys[i] == neutrino::color(v, v, v));
        }
        // the ends swapped where the second index is the lower; none for a bad range
        const std::vector <neutrino::color> red = gfx::linear_gradient(10, 0xff0000, 0, 0x000000);
        REQUIRE(red.size() == 11u);
        CHECK(red[0] == neutrino::color(0, 0, 0));
        CHECK(red[3] == neutrino::color(76, 0, 0));             // 255·(3·0.1f) = 76.5
        CHECK(red[10] == neutrino::color(255, 0, 0));
        CHECK(gfx::linear_gradient(3, 0, 3, 0xffffff).empty());
        CHECK(gfx::linear_gradient(0, 0, 256, 0xffffff).empty());
        CHECK(gfx::linear_gradient(-1, 0, 5, 0xffffff).empty());
        gfx::palette from{};
        gfx::palette to{};
        from[1] = neutrino::color(10, 200, 255);
        to[1] = neutrino::color(20, 100, 0);
        CHECK(gfx::fade_palette_lerp(from, to, 0.5f)[1] == neutrino::color(15, 150, 127));
        CHECK(gfx::fade_palette_lerp(from, to, 0)[1] == from[1]);
        CHECK(gfx::fade_palette_lerp(from, to, 1)[1] == to[1]);
        CHECK(gfx::fade_palette_lerp(from, to, 0.5f)[0] == neutrino::color(0, 0, 0));
    }

    TEST_CASE("the timeline counts from its first update, reports what it reached, and jumps back") {
        gfx::timeline t;
        t.update(1000);
        CHECK(t.now() == 0);
        t.update(1500);
        CHECK(t.now() == 500);
        CHECK(t.progress(400, 200) == 0.5f);
        CHECK(t.progress(500, 100) == 0.0f);
        CHECK(t.progress(0, 500) == 1.0f);
        CHECK_FALSE(t.progress(0, 499).has_value());
        CHECK_FALSE(t.progress(600, 100).has_value());
        CHECK_THROWS_AS(static_cast <void>(t.progress(500, 0)), std::invalid_argument);
        CHECK(t.reached(500));
        CHECK(t.reached(1));
        CHECK_FALSE(t.reached(501));
        CHECK_FALSE(t.reached(0));                              // it was at 0 before
        t.update(1600);
        CHECK_FALSE(t.reached(500));                            // passed in the update before
        t.jump(3000, 700);                                      // not there yet: nothing
        t.update(1700);
        CHECK(t.now() == 700);
        t.jump(3000, 700);
        t.update(2000);                                         // starts again, at 3000
        CHECK(t.now() == 3000);
        CHECK(t.reached(3000));
        t.update(2250);
        CHECK(t.now() == 3250);
    }

    TEST_CASE("fade_palette_time sets the fade while the time is in its span, and leaves the palette outside") {
        launcher_run run({});
        demoscene::screen s = demoscene::screen::create(demoscene::oldskewlish_x86);
        gfx::palette from{};
        gfx::palette to{};
        to.fill(neutrino::color(200, 100, 50));
        gfx::timeline t;
        t.update(0);
        t.update(500);
        gfx::fade_palette_time(s, t, 400, 200, from, to);
        CHECK(s.get_palette_color(0) == neutrino::color(100, 50, 25));
        CHECK(s.get_palette_color(255) == neutrino::color(100, 50, 25));
        gfx::fade_palette_time(s, t, 600, 200, to, from);       // still to come
        gfx::fade_palette_time(s, t, 0, 499, to, from);         // over
        CHECK(s.get_palette_color(7) == neutrino::color(100, 50, 25));
    }
}
