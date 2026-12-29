//
// Johan Gardhage's RETRO library's median cut: its palettes and shade tables, and the palettes
// its pictures carry.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <screen/retro_color.hh>

#include <neutrino/video/color.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::lib::retro_color") {
    TEST_CASE("RETRO's median cut lights each colour 128 ways and gives each the nearest of its 256") {
        using demoscene::dac_color;
        // The palette entry nearest @p c, the first of equals
        const auto nearest = [](const demoscene::retro_color::optimal_palette& p, const dac_color& c) {
            int best = 0;
            int distance = 12000;
            for (int n = 0; n < 256; ++n) {
                const dac_color& e = p.palette[static_cast <std::size_t>(n)];
                const int d = (e.r - c.r) * (e.r - c.r) + (e.g - c.g) * (e.g - c.g) + (e.b - c.b) * (e.b - c.b);
                if (d < distance) {
                    distance = d;
                    best = n;
                }
            }
            return best;
        };
        // white: black at the shade turned furthest from the light, white facing it
        const std::array <dac_color, 1> white{dac_color(63, 63, 63)};
        const auto lit = demoscene::retro_color::make_optimal_palette(white);
        CHECK(lit.shadetable[0] == nearest(lit, dac_color(0, 0, 0)));
        CHECK(lit.shadetable[127] == nearest(lit, dac_color(63, 63, 63)));
        // black has only the highlight: 0.7 of the light's 0.83, 63 times, at the shade facing it
        const std::array <dac_color, 1> black{dac_color(0, 0, 0)};
        const auto shine = demoscene::retro_color::make_optimal_palette(black);
        CHECK(shine.shadetable[0] == nearest(shine, dac_color(0, 0, 0)));
        CHECK(shine.shadetable[127] == nearest(shine, dac_color(36, 36, 36)));
        CHECK(shine.shadetable[127] != shine.shadetable[0]);
        // the table past the colours given is 0
        CHECK(std::all_of(shine.shadetable.begin() + 128, shine.shadetable.end(),
                          [](std::uint8_t entry) { return entry == 0; }));
        const std::vector <dac_color> too_many(33);
        CHECK_THROWS_AS((void) demoscene::retro_color::make_optimal_palette(too_many), std::invalid_argument);
        const std::vector <dac_color> most(32);
        CHECK_NOTHROW((void) demoscene::retro_color::make_optimal_palette(most));
    }

    // The hashes, FNV-1a over the bytes, are of what RETRO's own functions gave for the same
    // inputs, built with GCC on x86.
    TEST_CASE("RETRO's median cut gives RETRO's palette and shade table for 32 colours") {
        using demoscene::dac_color;
        std::array <dac_color, 32> colors{};
        for (std::size_t i = 0; i < colors.size(); ++i) {
            const auto n = static_cast <int>(i);
            colors[i] = dac_color((n * 37) % 64, (n * 37 + 11) % 64, (n * 37 + 22) % 64);
        }
        const auto cut = demoscene::retro_color::make_optimal_palette(colors);
        std::vector <std::uint8_t> palette;
        for (const dac_color& c : cut.palette) {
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

    TEST_CASE("RETRO's palettes are read unscaled: a picture's bytes as 6-bit DAC entries") {
        std::array <neutrino::color, 256> colors{};
        colors[0] = neutrino::color(63, 0, 32);
        colors[255] = neutrino::color(1, 2, 3);
        const std::array <demoscene::dac_color, 256> entries = demoscene::retro_color::unscaled(colors);
        CHECK(entries[0] == demoscene::dac_color(63, 0, 32));
        CHECK(entries[255] == demoscene::dac_color(1, 2, 3));
        CHECK(entries[1] == demoscene::dac_color(0, 0, 0));
        for (const neutrino::color past :
             {neutrino::color(64, 0, 0), neutrino::color(0, 64, 0), neutrino::color(0, 0, 64)}) {
            colors[7] = past;
            CHECK_THROWS_AS((void) demoscene::retro_color::unscaled(colors), std::invalid_argument);
        }
    }
}
