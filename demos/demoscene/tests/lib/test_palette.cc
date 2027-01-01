//
// The palettes several ported programs set the same way, and Pierre-Jean Turpeau's framework's
// colours, lerp, gradients and fades against what the framework set.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <stdexcept>
#include <vector>

#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>
#include <runtime/millisecond_timeline.hh>
#include <screen/display.hh>
#include <screen/palette.hh>
#include <screen/screen.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

// The colours 0xRRGGBB values name.
std::vector <neutrino::color> colors(std::initializer_list <std::uint32_t> rgb) {
    std::vector <neutrino::color> named;
    for (const std::uint32_t v : rgb) {
        named.push_back(demoscene::hex_color(v));
    }
    return named;
}

} // namespace

TEST_SUITE("demoscene::lib::palette") {
    using demoscene::dac_color;

    TEST_CASE("the mirrored ramps: x and 127 - x rise, 127 + x and 254 - x the second ramp, 255 left") {
        launcher_run run({});
        demoscene::screen s = demoscene::screen::create(demoscene::mode_13h);
        s.set_palette_color(255, neutrino::color(9, 8, 7));
        const auto first = [](int x) { return dac_color(1 + x / 4, x / 2, x); };
        const auto second = [](int x) { return dac_color(x, 2 + x / 4, x / 2); };
        demoscene::set_mirrored_ramps(s, first, second);
        const auto shown = [](const dac_color& c) { return neutrino::from_vga6(c.r, c.g, c.b); };
        for (int x = 0; x <= 63; ++x) {
            CAPTURE(x);
            CHECK(s.get_palette_color(x) == shown(first(x)));
            if (x > 0) {
                CHECK(s.get_palette_color(127 - x) == shown(first(x)));
            }
            CHECK(s.get_palette_color(127 + x) == shown(second(x)));
            CHECK(s.get_palette_color(254 - x) == shown(second(x)));
        }
        // 127 is written by both ramps at x = 0, the second last
        CHECK(s.get_palette_color(127) == shown(second(0)));
        CHECK(s.get_palette_color(255) == neutrino::color(9, 8, 7));
    }

    TEST_CASE("Gardhage's gradient: (from + (to - from)·(k / count))·4 in floats, truncated, a step short") {
        const std::vector <neutrino::color> ramp =
            demoscene::truncated_gradient(16, dac_color(0, 0, 0), dac_color(5, 0, 5));
        REQUIRE(ramp.size() == 16u);
        CHECK(ramp[0] == neutrino::color(0, 0, 0));
        CHECK(ramp[1] == neutrino::color(1, 0, 1));             // 5/16·4 = 1.25
        CHECK(ramp[8] == neutrino::color(10, 0, 10));           // 2.5·4
        CHECK(ramp[15] == neutrino::color(18, 0, 18));          // 75/16·4 = 18.75, short of 20
        // falling: 63 + (0 - 63)·(k / 32)
        const std::vector <neutrino::color> fall =
            demoscene::truncated_gradient(32, dac_color(63, 12, 0), dac_color(0, 0, 0));
        CHECK(fall[0] == neutrino::color(252, 48, 0));
        CHECK(fall[31] == neutrino::color(7, 1, 0));            // (63 - 61.03125)·4 = 7.875; 12/32·4 = 1.5
        // k / count first: 27·(14/24) is 15.749999 in floats, so 62, where 27·14/24 = 15.75 would give 63
        CHECK(demoscene::truncated_gradient(24, dac_color(0, 0, 0), dac_color(27, 0, 0))[14]
              == neutrino::color(62, 0, 0));
        // the same ends: flat
        for (const neutrino::color& c
             : demoscene::truncated_gradient(128, dac_color(63, 63, 63), dac_color(63, 63, 63))) {
            CHECK(c == neutrino::color(252, 252, 252));
        }
        CHECK(demoscene::truncated_gradient(0, dac_color(1, 2, 3), dac_color(4, 5, 6)).empty());
        CHECK_THROWS_AS(static_cast <void>(demoscene::truncated_gradient(-1, dac_color(), dac_color())),
                        std::invalid_argument);
    }

    TEST_CASE("read_dac_palette: three bytes an entry, red, green, blue; not 768 bytes or a byte past 63 throws") {
        std::vector <std::uint8_t> bytes(768, 0);
        bytes[3] = 1;
        bytes[4] = 2;
        bytes[5] = 3;
        bytes[765] = 63;
        const demoscene::dac_palette entries = demoscene::read_dac_palette(bytes);
        CHECK(entries[1].r == 1);
        CHECK(entries[1].g == 2);
        CHECK(entries[1].b == 3);
        CHECK(entries[255].r == 63);
        CHECK(entries[0].r == 0);
        bytes[766] = 64;
        CHECK_THROWS_AS(static_cast <void>(demoscene::read_dac_palette(bytes)), std::runtime_error);
        bytes.resize(767);
        CHECK_THROWS_AS(static_cast <void>(demoscene::read_dac_palette(bytes)), std::runtime_error);
    }

    TEST_CASE("the grey palette is entry i at (i, i, i)") {
        const neutrino::palette greys = demoscene::grey_palette();
        REQUIRE(greys.size() == 256u);
        for (std::size_t i = 0; i < greys.size(); ++i) {
            CAPTURE(i);
            const auto v = static_cast <std::uint8_t>(i);
            CHECK(greys.get_color(i) == neutrino::color(v, v, v));
        }
    }

    // The expected entries are what the framework's own functions set on the same calls
    TEST_CASE("Turpeau's lighting and trigonometric gradients are his framework's") {
        const auto f = [](double v) { return static_cast <float>(v); };
        const auto lighting = demoscene::lit_gradient(0, 255, {f(0.05), f(0.05), f(0.05)}, {f(0.8), f(0.2), f(0.2)},
                                                      {f(0.9), f(0.9), f(0.9)}, 20);
        const auto trig = demoscene::cosine_gradient(0, 255, {{{f(0.5), f(0.5), f(0.5)}, {f(0.5), f(0.5), f(0.5)},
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
        CHECK(demoscene::lit_gradient(7, 7, {f(0.2), f(0.4), f(0.6)}, {1, 1, 1}, {1, 1, 1}, 4) == colors({0x336699}));
        // -0.5·255 = -127.5 → -127 → 0x81; cos 0 = 1: 1.5·255 = 382.5 → 382 → 0x7e; 0.25·255 → 63
        CHECK(demoscene::cosine_gradient(3, 3, {{{f(-0.5), f(0.5), f(0.25)}, {0, 1, 0}, {0, 0, 0}, {0, 0, 0}}}) ==
              colors({0x817e3f}));
    }

    TEST_CASE("IntLerp works in floats and drops the fraction; the linear gradient and fade lerp each byte") {
        CHECK(demoscene::lerp_truncated(10, 20, 0.5f) == 15);
        CHECK(demoscene::lerp_truncated(20, 10, 0.25f) == 17);              // 17.5
        CHECK(demoscene::lerp_truncated(0, 3, 0.999f) == 2);
        // 0 to white over 0..255 steps by one exactly: the greys
        const std::vector <neutrino::color> greys = demoscene::linear_gradient(0, 0, 255, 0xffffff);
        REQUIRE(greys.size() == 256u);
        for (std::size_t i = 0; i < greys.size(); ++i) {
            CAPTURE(i);
            const auto v = static_cast <std::uint8_t>(i);
            CHECK(greys[i] == neutrino::color(v, v, v));
        }
        // the ends swapped where the second index is the lower; none for a bad range
        const std::vector <neutrino::color> red = demoscene::linear_gradient(10, 0xff0000, 0, 0x000000);
        REQUIRE(red.size() == 11u);
        CHECK(red[0] == neutrino::color(0, 0, 0));
        CHECK(red[3] == neutrino::color(76, 0, 0));             // 255·(3·0.1f) = 76.5
        CHECK(red[10] == neutrino::color(255, 0, 0));
        CHECK(demoscene::linear_gradient(3, 0, 3, 0xffffff).empty());
        CHECK(demoscene::linear_gradient(0, 0, 256, 0xffffff).empty());
        CHECK(demoscene::linear_gradient(-1, 0, 5, 0xffffff).empty());
        demoscene::palette_colors from{};
        demoscene::palette_colors to{};
        from[1] = neutrino::color(10, 200, 255);
        to[1] = neutrino::color(20, 100, 0);
        CHECK(demoscene::fade_palettes(from, to, 0.5f)[1] == neutrino::color(15, 150, 127));
        CHECK(demoscene::fade_palettes(from, to, 0)[1] == from[1]);
        CHECK(demoscene::fade_palettes(from, to, 1)[1] == to[1]);
        CHECK(demoscene::fade_palettes(from, to, 0.5f)[0] == neutrino::color(0, 0, 0));
    }

    TEST_CASE("fade_palettes_over_time sets the fade while the time is in its span, and leaves the palette outside") {
        launcher_run run({});
        demoscene::screen s = demoscene::screen::create(demoscene::mode_13h_framework);
        demoscene::palette_colors from{};
        demoscene::palette_colors to{};
        to.fill(neutrino::color(200, 100, 50));
        demoscene::millisecond_timeline t;
        t.update(0);
        t.update(500);
        demoscene::fade_palettes_over_time(s, t, 400, 200, from, to);
        CHECK(s.get_palette_color(0) == neutrino::color(100, 50, 25));
        CHECK(s.get_palette_color(255) == neutrino::color(100, 50, 25));
        demoscene::fade_palettes_over_time(s, t, 600, 200, to, from);       // still to come
        demoscene::fade_palettes_over_time(s, t, 0, 499, to, from);         // over
        CHECK(s.get_palette_color(7) == neutrino::color(100, 50, 25));
    }
}
