//
// Pierre-Jean Turpeau's framework: its colours, lerp, gradients and fades, against what the
// framework set.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include <runtime/oldskewlish_timeline.hh>
#include <screen/display.hh>
#include <screen/oldskewlish_color.hh>
#include <screen/screen.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

// The colours 0xRRGGBB values name.
std::vector <neutrino::color> colors(std::initializer_list <std::uint32_t> rgb) {
    std::vector <neutrino::color> named;
    for (const std::uint32_t v : rgb) {
        named.push_back(demoscene::oldskewlish_color::to_color(v));
    }
    return named;
}

} // namespace

TEST_SUITE("demoscene::lib::oldskewlish_color") {
    namespace color = demoscene::oldskewlish_color;

    // The expected entries are what the framework's own functions set on the same calls
    TEST_CASE("Turpeau's lighting and trigonometric gradients are his framework's") {
        const auto f = [](double v) { return static_cast <float>(v); };
        const auto lighting = color::lighting_gradient(0, 255, {f(0.05), f(0.05), f(0.05)}, {f(0.8), f(0.2), f(0.2)},
                                                     {f(0.9), f(0.9), f(0.9)}, 20);
        const auto trig = color::trigonometric_gradient(0, 255, {{{f(0.5), f(0.5), f(0.5)}, {f(0.5), f(0.5), f(0.5)},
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
        CHECK(color::lighting_gradient(7, 7, {f(0.2), f(0.4), f(0.6)}, {1, 1, 1}, {1, 1, 1}, 4) == colors({0x336699}));
        // -0.5·255 = -127.5 → -127 → 0x81; cos 0 = 1: 1.5·255 = 382.5 → 382 → 0x7e; 0.25·255 → 63
        CHECK(color::trigonometric_gradient(3, 3, {{{f(-0.5), f(0.5), f(0.25)}, {0, 1, 0}, {0, 0, 0}, {0, 0, 0}}}) ==
              colors({0x817e3f}));
    }

    TEST_CASE("IntLerp works in floats and drops the fraction; the linear gradient and fade lerp each byte") {
        CHECK(color::int_lerp(10, 20, 0.5f) == 15);
        CHECK(color::int_lerp(20, 10, 0.25f) == 17);              // 17.5
        CHECK(color::int_lerp(0, 3, 0.999f) == 2);
        // 0 to white over 0..255 steps by one exactly: the greys
        const std::vector <neutrino::color> greys = color::linear_gradient(0, 0, 255, 0xffffff);
        REQUIRE(greys.size() == 256u);
        for (std::size_t i = 0; i < greys.size(); ++i) {
            CAPTURE(i);
            const auto v = static_cast <std::uint8_t>(i);
            CHECK(greys[i] == neutrino::color(v, v, v));
        }
        // the ends swapped where the second index is the lower; none for a bad range
        const std::vector <neutrino::color> red = color::linear_gradient(10, 0xff0000, 0, 0x000000);
        REQUIRE(red.size() == 11u);
        CHECK(red[0] == neutrino::color(0, 0, 0));
        CHECK(red[3] == neutrino::color(76, 0, 0));             // 255·(3·0.1f) = 76.5
        CHECK(red[10] == neutrino::color(255, 0, 0));
        CHECK(color::linear_gradient(3, 0, 3, 0xffffff).empty());
        CHECK(color::linear_gradient(0, 0, 256, 0xffffff).empty());
        CHECK(color::linear_gradient(-1, 0, 5, 0xffffff).empty());
        color::palette from{};
        color::palette to{};
        from[1] = neutrino::color(10, 200, 255);
        to[1] = neutrino::color(20, 100, 0);
        CHECK(color::fade_palette_lerp(from, to, 0.5f)[1] == neutrino::color(15, 150, 127));
        CHECK(color::fade_palette_lerp(from, to, 0)[1] == from[1]);
        CHECK(color::fade_palette_lerp(from, to, 1)[1] == to[1]);
        CHECK(color::fade_palette_lerp(from, to, 0.5f)[0] == neutrino::color(0, 0, 0));
    }

    TEST_CASE("fade_palette_time sets the fade while the time is in its span, and leaves the palette outside") {
        launcher_run run({});
        demoscene::screen s = demoscene::screen::create(demoscene::oldskewlish_x86);
        color::palette from{};
        color::palette to{};
        to.fill(neutrino::color(200, 100, 50));
        demoscene::oldskewlish_timeline t;
        t.update(0);
        t.update(500);
        color::fade_palette_time(s, t, 400, 200, from, to);
        CHECK(s.get_palette_color(0) == neutrino::color(100, 50, 25));
        CHECK(s.get_palette_color(255) == neutrino::color(100, 50, 25));
        color::fade_palette_time(s, t, 600, 200, to, from);       // still to come
        color::fade_palette_time(s, t, 0, 499, to, from);         // over
        CHECK(s.get_palette_color(7) == neutrino::color(100, 50, 25));
    }
}
