//
// The palettes several ported programs set the same way.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>
#include <screen/display.hh>
#include <screen/palette.hh>
#include <screen/screen.hh>

#include "../harness.hh"

using namespace demoscene::test;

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
            demoscene::retro_gradient(16, dac_color(0, 0, 0), dac_color(5, 0, 5));
        REQUIRE(ramp.size() == 16u);
        CHECK(ramp[0] == neutrino::color(0, 0, 0));
        CHECK(ramp[1] == neutrino::color(1, 0, 1));             // 5/16·4 = 1.25
        CHECK(ramp[8] == neutrino::color(10, 0, 10));           // 2.5·4
        CHECK(ramp[15] == neutrino::color(18, 0, 18));          // 75/16·4 = 18.75, short of 20
        // falling: 63 + (0 - 63)·(k / 32)
        const std::vector <neutrino::color> fall =
            demoscene::retro_gradient(32, dac_color(63, 12, 0), dac_color(0, 0, 0));
        CHECK(fall[0] == neutrino::color(252, 48, 0));
        CHECK(fall[31] == neutrino::color(7, 1, 0));            // (63 - 61.03125)·4 = 7.875; 12/32·4 = 1.5
        // k / count first: 27·(14/24) is 15.749999 in floats, so 62, where 27·14/24 = 15.75 would give 63
        CHECK(demoscene::retro_gradient(24, dac_color(0, 0, 0), dac_color(27, 0, 0))[14] == neutrino::color(62, 0, 0));
        // the same ends: flat
        for (const neutrino::color& c : demoscene::retro_gradient(128, dac_color(63, 63, 63), dac_color(63, 63, 63))) {
            CHECK(c == neutrino::color(252, 252, 252));
        }
        CHECK(demoscene::retro_gradient(0, dac_color(1, 2, 3), dac_color(4, 5, 6)).empty());
        CHECK_THROWS_AS(static_cast <void>(demoscene::retro_gradient(-1, dac_color(), dac_color())),
                        std::invalid_argument);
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
}
