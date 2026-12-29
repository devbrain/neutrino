//
// Johan Gardhage's RETRO library's median cut: its palettes and shade tables.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <screen/retro_color.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::lib::retro_color") {
    TEST_CASE("RETRO's median cut lights each colour 128 ways and gives each the nearest of its 256") {
        using demoscene::retro_color::rgb;
        // The palette entry nearest @p c, the first of equals
        const auto nearest = [](const demoscene::retro_color::optimal_palette& p, const rgb& c) {
            int best = 0;
            int distance = 12000;
            for (int n = 0; n < 256; ++n) {
                const rgb& e = p.palette[static_cast <std::size_t>(n)];
                const int d = (e.r - c.r) * (e.r - c.r) + (e.g - c.g) * (e.g - c.g) + (e.b - c.b) * (e.b - c.b);
                if (d < distance) {
                    distance = d;
                    best = n;
                }
            }
            return best;
        };
        // white: black at the shade turned furthest from the light, white facing it
        const std::array <rgb, 1> white{{{.r = 63, .g = 63, .b = 63}}};
        const auto lit = demoscene::retro_color::make_optimal_palette(white);
        CHECK(lit.shadetable[0] == nearest(lit, rgb{.r = 0, .g = 0, .b = 0}));
        CHECK(lit.shadetable[127] == nearest(lit, rgb{.r = 63, .g = 63, .b = 63}));
        // black has only the highlight: 0.7 of the light's 0.83, 63 times, at the shade facing it
        const std::array <rgb, 1> black{{{.r = 0, .g = 0, .b = 0}}};
        const auto shine = demoscene::retro_color::make_optimal_palette(black);
        CHECK(shine.shadetable[0] == nearest(shine, rgb{.r = 0, .g = 0, .b = 0}));
        CHECK(shine.shadetable[127] == nearest(shine, rgb{.r = 36, .g = 36, .b = 36}));
        CHECK(shine.shadetable[127] != shine.shadetable[0]);
        // the table past the colours given is 0
        CHECK(std::all_of(shine.shadetable.begin() + 128, shine.shadetable.end(),
                          [](std::uint8_t entry) { return entry == 0; }));
        // components past 6 bits are 63
        const std::array <rgb, 2> past{{{.r = 200, .g = 0, .b = 64}, {.r = 10, .g = 20, .b = 30}}};
        const std::array <rgb, 2> held{{{.r = 63, .g = 0, .b = 63}, {.r = 10, .g = 20, .b = 30}}};
        const auto a = demoscene::retro_color::make_optimal_palette(past);
        const auto b = demoscene::retro_color::make_optimal_palette(held);
        CHECK(a.shadetable == b.shadetable);
        for (std::size_t n = 0; n < 256; ++n) {
            CHECK(a.palette[n].r == b.palette[n].r);
            CHECK(a.palette[n].g == b.palette[n].g);
            CHECK(a.palette[n].b == b.palette[n].b);
            CHECK(a.palette[n].r <= 63);
            CHECK(a.palette[n].g <= 63);
            CHECK(a.palette[n].b <= 63);
        }
        const std::vector <rgb> too_many(33);
        CHECK_THROWS_AS((void) demoscene::retro_color::make_optimal_palette(too_many), std::invalid_argument);
        const std::vector <rgb> most(32);
        CHECK_NOTHROW((void) demoscene::retro_color::make_optimal_palette(most));
    }

    // The hashes, FNV-1a over the bytes, are of what RETRO's own functions gave for the same
    // inputs, built with GCC on x86.
    TEST_CASE("RETRO's median cut gives RETRO's palette and shade table for 32 colours") {
        using demoscene::retro_color::rgb;
        std::array <rgb, 32> colors{};
        for (std::size_t i = 0; i < colors.size(); ++i) {
            colors[i] = rgb{.r = static_cast <std::uint8_t>((i * 37) % 64),
                            .g = static_cast <std::uint8_t>((i * 37 + 11) % 64),
                            .b = static_cast <std::uint8_t>((i * 37 + 22) % 64)};
        }
        const auto cut = demoscene::retro_color::make_optimal_palette(colors);
        std::vector <std::uint8_t> palette;
        for (const rgb& c : cut.palette) {
            palette.insert(palette.end(), {c.r, c.g, c.b});
        }
        CHECK(fnv1a(palette) == 0x3e21b5ed);
        CHECK(fnv1a(cut.shadetable) == 0x49c48b25);
        CHECK(cut.palette[100].r == 18);
        CHECK(cut.palette[100].g == 23);
        CHECK(cut.palette[100].b == 1);
        CHECK(cut.palette[255].r == 58);
        CHECK(cut.shadetable[127] == 248);
        CHECK(cut.shadetable[2000] == 108);
        CHECK(cut.shadetable[4095] == 252);
    }
}
