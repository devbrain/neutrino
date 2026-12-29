//
// Tests for palette_builder and the ready palettes: sizes, each way of writing entries,
// ramp rounding and ramps through stops, refusals that leave the builder as it was, and the
// EGA and VGA colours.
//
#include <doctest/doctest.h>

#include <neutrino/video/image/palette.hh>
#include <neutrino/video/image/palette_builder.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    // Every colour of @p pal, in order.
    std::vector <color> colors_of(const palette& pal) {
        std::vector <color> out;
        for (std::size_t i = 0; i < pal.size(); ++i) {
            out.push_back(pal.get_color(i));
        }
        return out;
    }

    std::vector <color> built(palette_builder&& b) {
        return colors_of(std::move(b).build());
    }

    constexpr color black{0, 0, 0, 255};
}

TEST_SUITE("neutrino::palette_builder") {
    TEST_CASE("starts with every entry opaque black, 1 to 256 of them") {
        for (const int count : {1, 16, 256}) {
            CAPTURE(count);
            palette_builder b(count);
            CHECK(b.size() == count);
            CHECK(built(std::move(b)) == std::vector <color>(static_cast <std::size_t>(count), black));
        }
        CHECK_THROWS_AS(palette_builder(0), std::runtime_error);
        CHECK_THROWS_AS(palette_builder(257), std::runtime_error);
        CHECK_THROWS_AS(palette_builder(-1), std::runtime_error);
    }

    TEST_CASE("set writes one entry, or a run of them, alpha as given") {
        palette_builder b(8);
        b.set(0, color{1, 2, 3, 0});
        const std::array <color, 3> run{color{10, 20, 30, 255}, color{40, 50, 60, 128}, color{70, 80, 90, 255}};
        b.set(5, run);
        b.set(7, color{200, 201, 202, 203}); // a later write replaces an earlier one
        const std::vector <color> got = built(std::move(b));
        CHECK(got == std::vector <color>{color{1, 2, 3, 0}, black, black, black, black,
                                         run[0], run[1], color{200, 201, 202, 203}});
    }

    TEST_CASE("set refuses entries outside the palette, and leaves it as it was") {
        palette_builder b(4);
        b.set(1, color{9, 9, 9, 255});
        CHECK_THROWS_AS(b.set(4, black), std::runtime_error);
        CHECK_THROWS_AS(b.set(-1, black), std::runtime_error);
        const std::array <color, 2> two{color{1, 1, 1, 255}, color{2, 2, 2, 255}};
        CHECK_THROWS_AS(b.set(3, two), std::runtime_error);
        CHECK_THROWS_AS(b.set(-1, two), std::runtime_error);
        CHECK_THROWS_AS(b.set(0, std::span <const color>{}), std::runtime_error);
        CHECK(built(std::move(b)) == std::vector <color>{black, color{9, 9, 9, 255}, black, black});
    }

    TEST_CASE("ramp steps evenly between its ends, each channel rounded to nearest") {
        palette_builder b(8);
        b.ramp(1, 4, color{0, 0, 0, 255}, color{255, 30, 0, 0});
        b.ramp(5, 7, color{0, 0, 0, 0}, color{255, 1, 100, 255});
        const std::vector <color> got = built(std::move(b));
        CHECK(got[0] == black);
        // A third of 255 is 85, a third of 30 is 10; alpha falls 255, 170, 85, 0.
        CHECK(got[1] == color{0, 0, 0, 255});
        CHECK(got[2] == color{85, 10, 0, 170});
        CHECK(got[3] == color{170, 20, 0, 85});
        CHECK(got[4] == color{255, 30, 0, 0});
        // Halves round up: 127.5 is 128, 0.5 is 1.
        CHECK(got[5] == color{0, 0, 0, 0});
        CHECK(got[6] == color{128, 1, 50, 128});
        CHECK(got[7] == color{255, 1, 100, 255});
    }

    TEST_CASE("a ramp written backwards gives the same entries in reverse") {
        const color a{3, 250, 17, 99};
        const color b{240, 8, 201, 7};
        palette_builder forward(10);
        palette_builder backward(10);
        forward.ramp(0, 9, a, b);
        backward.ramp(0, 9, b, a);
        std::vector <color> there = built(std::move(forward));
        const std::vector <color> back = built(std::move(backward));
        std::reverse(there.begin(), there.end());
        CHECK(there == back);
    }

    TEST_CASE("a ramp of one entry writes its first colour; a bad ramp writes nothing") {
        palette_builder b(4);
        b.ramp(2, 2, color{7, 8, 9, 255}, color{100, 100, 100, 255});
        CHECK_THROWS_AS(b.ramp(3, 1, black, black), std::runtime_error);
        CHECK_THROWS_AS(b.ramp(2, 4, color{1, 1, 1, 255}, black), std::runtime_error);
        CHECK_THROWS_AS(b.ramp(-1, 1, color{1, 1, 1, 255}, black), std::runtime_error);
        CHECK_THROWS_AS(b.ramp(std::numeric_limits <int>::min(), 0, color{1, 1, 1, 255}, black), std::runtime_error);
        CHECK_THROWS_AS(b.ramp(0, std::numeric_limits <int>::max(), color{1, 1, 1, 255}, black), std::runtime_error);
        CHECK(built(std::move(b)) == std::vector <color>{black, black, color{7, 8, 9, 255}, black});
    }

    TEST_CASE("a ramp through stops ramps from each stop to the next, the stops' entries their colours") {
        const color navy{0, 40, 120, 255};
        const color cyan{40, 220, 255, 255};
        const color white{255, 255, 255, 255};
        palette_builder through(8);
        through.ramp({{1, navy}, {4, cyan}, {7, white}});
        palette_builder pairs(8);
        pairs.ramp(1, 4, navy, cyan);
        pairs.ramp(4, 7, cyan, white);
        const std::vector <color> got = built(std::move(through));
        CHECK(got == built(std::move(pairs)));
        CHECK(got[0] == black);
        CHECK(got[1] == navy);
        CHECK(got[4] == cyan);
        CHECK(got[7] == white);

        // A jump is two stops on neighbouring entries; a table of stops is a span
        const std::array <palette_stop, 4> jump{{{0, black}, {2, navy}, {3, white}, {5, cyan}}};
        palette_builder b(6);
        b.ramp(jump);
        const std::vector <color> jumped = built(std::move(b));
        CHECK(jumped[2] == navy);
        CHECK(jumped[3] == white);
        CHECK(jumped[5] == cyan);

        palette_builder one(3);
        one.ramp({{1, cyan}});
        CHECK(built(std::move(one)) == std::vector <color>{black, cyan, black});
    }

    TEST_CASE("a ramp through stops refuses none, one outside, or one not after the one before; and writes nothing") {
        const color red{255, 0, 0, 255};
        palette_builder b(4);
        CHECK_THROWS_AS(b.ramp(std::span <const palette_stop>{}), std::runtime_error);
        CHECK_THROWS_AS(b.ramp({{0, red}, {4, red}}), std::runtime_error);
        CHECK_THROWS_AS(b.ramp({{-1, red}, {2, red}}), std::runtime_error);
        CHECK_THROWS_AS(b.ramp({{0, red}, {2, red}, {2, red}}), std::runtime_error);
        CHECK_THROWS_AS(b.ramp({{0, red}, {3, red}, {1, red}}), std::runtime_error);
        CHECK_THROWS_AS(b.ramp({{2, red}, {std::numeric_limits <int>::max(), red}}), std::runtime_error);
        CHECK(built(std::move(b)) == std::vector <color>(4, black));
    }

    TEST_CASE("place copies every colour of another palette into a run") {
        palette_builder bank_builder(3);
        bank_builder.set(0, color{1, 2, 3, 255});
        bank_builder.set(1, color{4, 5, 6, 0});
        bank_builder.set(2, color{7, 8, 9, 255});
        const palette bank = std::move(bank_builder).build();
        palette_builder b(6);
        b.place(3, bank);
        CHECK_THROWS_AS(b.place(4, bank), std::runtime_error);
        CHECK_THROWS_AS(b.place(-1, bank), std::runtime_error);
        CHECK_THROWS_AS(b.place(0, palette{}), std::runtime_error);
        CHECK(built(std::move(b)) == std::vector <color>{black, black, black, color{1, 2, 3, 255},
                                                         color{4, 5, 6, 0}, color{7, 8, 9, 255}});
    }

    TEST_CASE("load reads rgb8 and vga6 triples, opaque, from an entry on") {
        palette_builder b(5);
        b.set(0, color{1, 1, 1, 0});
        const std::vector <std::uint8_t> rgb{12, 200, 255, 0, 64, 128};
        const std::vector <std::uint8_t> vga{0, 32, 63};
        b.load(1, rgb, palette_encoding::rgb8);
        b.load(4, vga, palette_encoding::vga6);
        CHECK(built(std::move(b)) == std::vector <color>{color{1, 1, 1, 0}, color{12, 200, 255, 255},
                                                         color{0, 64, 128, 255}, black, color{0, 130, 255, 255}});
    }

    TEST_CASE("load refuses a bad table, and writes nothing of it") {
        palette_builder b(4);
        const std::vector <std::uint8_t> empty;
        const std::vector <std::uint8_t> ragged{1, 2, 3, 4};
        const std::vector <std::uint8_t> two{1, 2, 3, 4, 5, 6};
        const std::vector <std::uint8_t> bright{10, 20, 30, 40, 64, 50};
        CHECK_THROWS_AS(b.load(0, empty, palette_encoding::rgb8), std::runtime_error);
        CHECK_THROWS_AS(b.load(0, ragged, palette_encoding::rgb8), std::runtime_error);
        CHECK_THROWS_AS(b.load(3, two, palette_encoding::rgb8), std::runtime_error);
        CHECK_THROWS_AS(b.load(-1, two, palette_encoding::rgb8), std::runtime_error);
        // The first entry of this one is good; it is not written either.
        CHECK_THROWS_AS(b.load(0, bright, palette_encoding::vga6), std::runtime_error);
        CHECK(built(std::move(b)) == std::vector <color>(4, black));
    }
}

TEST_SUITE("neutrino ready palettes") {
    TEST_CASE("ega_palette holds the 16 EGA colours") {
        const std::vector <color> ega = colors_of(ega_palette());
        REQUIRE(ega.size() == 16);
        CHECK(ega[0] == color{0, 0, 0, 255});
        CHECK(ega[1] == color{0, 0, 170, 255});
        CHECK(ega[6] == color{170, 85, 0, 255}); // brown, not dark yellow
        CHECK(ega[7] == color{170, 170, 170, 255});
        CHECK(ega[8] == color{85, 85, 85, 255});
        CHECK(ega[9] == color{85, 85, 255, 255});
        CHECK(ega[14] == color{255, 255, 85, 255});
        CHECK(ega[15] == color{255, 255, 255, 255});
    }

    TEST_CASE("vga_palette holds the VGA BIOS's 256 mode 13h colours") {
        const std::vector <color> vga = colors_of(vga_palette());
        REQUIRE(vga.size() == 256);
        const std::vector <color> ega = colors_of(ega_palette());
        CHECK(std::vector <color>(vga.begin(), vga.begin() + 16) == ega);
        // The VGA BIOS's table, 0xRRGGBB, each 6-bit DAC channel widened to 8 bits.
        constexpr std::array <std::uint32_t, 256> bios{
            0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
            0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff,
            0x000000, 0x141414, 0x202020, 0x2c2c2c, 0x383838, 0x454545, 0x515151, 0x616161,
            0x717171, 0x828282, 0x929292, 0xa2a2a2, 0xb6b6b6, 0xcbcbcb, 0xe3e3e3, 0xffffff,
            0x0000ff, 0x4100ff, 0x7d00ff, 0xbe00ff, 0xff00ff, 0xff00be, 0xff007d, 0xff0041,
            0xff0000, 0xff4100, 0xff7d00, 0xffbe00, 0xffff00, 0xbeff00, 0x7dff00, 0x41ff00,
            0x00ff00, 0x00ff41, 0x00ff7d, 0x00ffbe, 0x00ffff, 0x00beff, 0x007dff, 0x0041ff,
            0x7d7dff, 0x9e7dff, 0xbe7dff, 0xdf7dff, 0xff7dff, 0xff7ddf, 0xff7dbe, 0xff7d9e,
            0xff7d7d, 0xff9e7d, 0xffbe7d, 0xffdf7d, 0xffff7d, 0xdfff7d, 0xbeff7d, 0x9eff7d,
            0x7dff7d, 0x7dff9e, 0x7dffbe, 0x7dffdf, 0x7dffff, 0x7ddfff, 0x7dbeff, 0x7d9eff,
            0xb6b6ff, 0xc7b6ff, 0xdbb6ff, 0xebb6ff, 0xffb6ff, 0xffb6eb, 0xffb6db, 0xffb6c7,
            0xffb6b6, 0xffc7b6, 0xffdbb6, 0xffebb6, 0xffffb6, 0xebffb6, 0xdbffb6, 0xc7ffb6,
            0xb6ffb6, 0xb6ffc7, 0xb6ffdb, 0xb6ffeb, 0xb6ffff, 0xb6ebff, 0xb6dbff, 0xb6c7ff,
            0x000071, 0x1c0071, 0x380071, 0x550071, 0x710071, 0x710055, 0x710038, 0x71001c,
            0x710000, 0x711c00, 0x713800, 0x715500, 0x717100, 0x557100, 0x387100, 0x1c7100,
            0x007100, 0x00711c, 0x007138, 0x007155, 0x007171, 0x005571, 0x003871, 0x001c71,
            0x383871, 0x453871, 0x553871, 0x613871, 0x713871, 0x713861, 0x713855, 0x713845,
            0x713838, 0x714538, 0x715538, 0x716138, 0x717138, 0x617138, 0x557138, 0x457138,
            0x387138, 0x387145, 0x387155, 0x387161, 0x387171, 0x386171, 0x385571, 0x384571,
            0x515171, 0x595171, 0x615171, 0x695171, 0x715171, 0x715169, 0x715161, 0x715159,
            0x715151, 0x715951, 0x716151, 0x716951, 0x717151, 0x697151, 0x617151, 0x597151,
            0x517151, 0x517159, 0x517161, 0x517169, 0x517171, 0x516971, 0x516171, 0x515971,
            0x000041, 0x100041, 0x200041, 0x300041, 0x410041, 0x410030, 0x410020, 0x410010,
            0x410000, 0x411000, 0x412000, 0x413000, 0x414100, 0x304100, 0x204100, 0x104100,
            0x004100, 0x004110, 0x004120, 0x004130, 0x004141, 0x003041, 0x002041, 0x001041,
            0x202041, 0x282041, 0x302041, 0x382041, 0x412041, 0x412038, 0x412030, 0x412028,
            0x412020, 0x412820, 0x413020, 0x413820, 0x414120, 0x384120, 0x304120, 0x284120,
            0x204120, 0x204128, 0x204130, 0x204138, 0x204141, 0x203841, 0x203041, 0x202841,
            0x2c2c41, 0x302c41, 0x342c41, 0x3c2c41, 0x412c41, 0x412c3c, 0x412c34, 0x412c30,
            0x412c2c, 0x41302c, 0x41342c, 0x413c2c, 0x41412c, 0x3c412c, 0x34412c, 0x30412c,
            0x2c412c, 0x2c4130, 0x2c4134, 0x2c413c, 0x2c4141, 0x2c3c41, 0x2c3441, 0x2c3041,
            0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000
        };
        for (std::size_t i = 0; i < 256; ++i) {
            CAPTURE(i);
            const std::uint32_t v = bios[i];
            CHECK(vga[i] == color{static_cast <std::uint8_t>(v >> 16), static_cast <std::uint8_t>(v >> 8),
                                  static_cast <std::uint8_t>(v), 255});
        }
    }

    TEST_CASE("cga_palette holds a background and the three colours of a set") {
        const std::vector <color> ega = colors_of(ega_palette());
        const auto picked = [&](std::initializer_list <int> indices) {
            std::vector <color> out;
            for (const int i : indices) {
                out.push_back(ega[static_cast <std::size_t>(i)]);
            }
            return out;
        };
        CHECK(colors_of(cga_palette(cga_set::green_red_brown)) == picked({0, 2, 4, 6}));
        CHECK(colors_of(cga_palette(cga_set::green_red_brown, true)) == picked({0, 10, 12, 14}));
        CHECK(colors_of(cga_palette(cga_set::cyan_magenta_white)) == picked({0, 3, 5, 7}));
        CHECK(colors_of(cga_palette(cga_set::cyan_magenta_white, true)) == picked({0, 11, 13, 15}));
        CHECK(colors_of(cga_palette(cga_set::cyan_red_white)) == picked({0, 3, 4, 7}));
        CHECK(colors_of(cga_palette(cga_set::cyan_red_white, true)) == picked({0, 11, 12, 15}));
        // The background is any EGA colour, the bright bit leaving it alone.
        CHECK(colors_of(cga_palette(cga_set::cyan_magenta_white, true, 1)) == picked({1, 11, 13, 15}));
        CHECK(colors_of(cga_palette(cga_set::green_red_brown, false, 15)) == picked({15, 2, 4, 6}));
        CHECK_THROWS_AS((void) cga_palette(cga_set::green_red_brown, false, 16), std::runtime_error);
    }

    TEST_CASE("each call gives a palette of its own") {
        palette first = ega_palette();
        const palette second = ega_palette();
        REQUIRE(first.set_color(0, color{1, 2, 3, 255}));
        CHECK(second.get_color(0) == black);
    }
}
