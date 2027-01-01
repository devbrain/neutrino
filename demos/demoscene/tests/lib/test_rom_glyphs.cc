//
// The BIOS ROM fonts as the programs read them: the glyphs' rows and pixels, and text written
// with them pixel by pixel.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

#include <text/rom_glyphs.hh>

namespace {

    using demoscene::rom_glyphs;

} // namespace

TEST_SUITE("demoscene::lib::rom_glyphs") {
    TEST_CASE("the ROM fonts are the IBM BIOS's, the leftmost pixel in bit 7, a glyph for every byte") {
        // no application: the tables are the engine's own
        const rom_glyphs cga = rom_glyphs::of(neutrino::bios_font::cga_8x8);
        const rom_glyphs vga = rom_glyphs::of(neutrino::bios_font::vga_8x16);
        CHECK(cga.height() == 8);
        CHECK(rom_glyphs::of(neutrino::bios_font::ega_8x14).height() == 14);
        CHECK(vga.height() == 16);
        const auto glyph_of = [](const rom_glyphs& font, int height, int c) {
            const std::span <const std::uint8_t> g = font.glyph(static_cast <unsigned char>(c));
            REQUIRE(g.size() == static_cast <std::size_t>(height));
            return std::vector <std::uint8_t>(g.begin(), g.end());
        };
        using bytes = std::vector <std::uint8_t>;
        CHECK(glyph_of(cga, 8, 'A') == bytes{0x30, 0x78, 0xCC, 0xCC, 0xFC, 0xCC, 0xCC, 0x00});
        CHECK(glyph_of(cga, 8, 0x01) == bytes{0x7E, 0x81, 0xA5, 0x81, 0xBD, 0x99, 0x81, 0x7E});
        CHECK(glyph_of(cga, 8, 0x80) == bytes{0x78, 0xCC, 0xC0, 0xCC, 0x78, 0x18, 0x0C, 0x78});
        CHECK(glyph_of(cga, 8, 0xB0) == bytes{0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88});
        CHECK(glyph_of(vga, 16, 'A') == bytes{0x00, 0x00, 0x10, 0x38, 0x6C, 0xC6, 0xC6, 0xFE,
                                              0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00});
        CHECK(glyph_of(vga, 16, 0x80) == bytes{0x00, 0x00, 0x3C, 0x66, 0xC2, 0xC0, 0xC0, 0xC0,
                                               0xC2, 0x66, 0x3C, 0x0C, 0x06, 0x7C, 0x00, 0x00});
        CHECK(glyph_of(vga, 16, 0xDD) == bytes(16, 0xF0));    // the left half block
        // Every byte but the blank ones (NUL, space, non-breaking space) draws something.
        for (int c = 1; c < 255; ++c) {
            if (c == ' ') {
                continue;
            }
            CAPTURE(c);
            for (const auto& [font, height] : {std::pair{&cga, 8}, std::pair{&vga, 16}}) {
                const bytes g = glyph_of(*font, height, c);
                CHECK(std::any_of(g.begin(), g.end(), [](std::uint8_t row) { return row != 0; }));
            }
        }
    }

    TEST_CASE("glyph_bit: column 0 is bit 7, column 7 bit 0") {
        static_assert(demoscene::glyph_bit(0x80, 0));
        for (int column = 0; column < 8; ++column) {
            CAPTURE(column);
            CHECK(demoscene::glyph_bit(0x30, column) == (column == 2 || column == 3));
            CHECK(demoscene::glyph_bit(static_cast <std::uint8_t>(0x80 >> column), column));
            CHECK_FALSE(demoscene::glyph_bit(static_cast <std::uint8_t>(~(0x80 >> column)), column));
        }
    }

    TEST_CASE("a row is the glyph's byte; a pixel is its bit, column 0 the leftmost") {
        const rom_glyphs cga = rom_glyphs::of(neutrino::bios_font::cga_8x8);
        CHECK(cga.row('A', 0) == 0x30);
        CHECK(cga.row('A', 4) == 0xFC);
        CHECK(cga.row(0xDB, 7) == 0xFF);
        // 'A''s top row, 0x30: columns 2 and 3
        for (int column = 0; column < 8; ++column) {
            CAPTURE(column);
            CHECK(cga.lit('A', 0, column) == (column == 2 || column == 3));
        }
        CHECK(cga.lit(0xDB, 7, 0));
        CHECK(cga.lit(0xDB, 7, 7));
        // past the byte's bits, as a shift reads it
        CHECK_FALSE(cga.lit(0xDB, 7, -1));
        CHECK_FALSE(cga.lit(0xDB, 7, 8));
        CHECK_THROWS_AS(static_cast <void>(cga.row('A', 8)), std::out_of_range);
        CHECK_THROWS_AS(static_cast <void>(cga.row('A', -1)), std::out_of_range);
        CHECK_THROWS_AS(static_cast <void>(cga.lit('A', 8, 0)), std::out_of_range);
        const rom_glyphs vga = rom_glyphs::of(neutrino::bios_font::vga_8x16);
        CHECK(vga.row('A', 15) == 0x00);
        CHECK(vga.lit(0xDD, 15, 3));                    // the left half block
        CHECK_FALSE(vga.lit(0xDD, 15, 4));
    }

    TEST_CASE("text is written character by character, each glyph top row first, left to right") {
        const rom_glyphs cga = rom_glyphs::of(neutrino::bios_font::cga_8x8);
        std::vector <std::tuple <int, int, int, int>> seen;
        demoscene::for_each_text_pixel(cga, "A\xDB", {10, 20}, [&](int x, int y, int row, int column) {
            seen.emplace_back(x, y, row, column);
        });
        std::vector <std::tuple <int, int, int, int>> expected;
        for (int i = 0; i < 2; ++i) {
            const unsigned char c = i == 0 ? 'A' : 0xDB;
            for (int row = 0; row < 8; ++row) {
                for (int column = 0; column < 8; ++column) {
                    if (cga.lit(c, row, column)) {
                        expected.emplace_back(10 + 8 * i + column, 20 + row, row, column);
                    }
                }
            }
        }
        CHECK(seen == expected);
        CHECK(seen.size() == 28 + 64);                              // 'A''s pixels, then the block's
        CHECK(seen.front() == std::tuple{12, 20, 0, 2});            // 'A''s top row: columns 2 and 3
        CHECK(seen[28] == std::tuple{18, 20, 0, 0});                // the block, 8 pixels on
        // the (x, y) form gets the same pixels
        std::vector <std::pair <int, int>> at;
        demoscene::for_each_text_pixel(cga, "A\xDB", {10, 20}, [&](int x, int y) { at.emplace_back(x, y); });
        REQUIRE(at.size() == seen.size());
        for (std::size_t i = 0; i < at.size(); ++i) {
            CHECK(at[i] == std::pair{std::get <0>(seen[i]), std::get <1>(seen[i])});
        }
        int calls = 0;
        demoscene::for_each_text_pixel(cga, "  ", {0, 0}, [&](int, int) { ++calls; });
        CHECK(calls == 0);
    }

    TEST_CASE("centred is where a run starts in the middle, rounded towards 0") {
        CHECK(demoscene::centred(320, 80) == 120);
        CHECK(demoscene::centred(5, 2) == 1);
        CHECK(demoscene::centred(256, 264) == -4);
        CHECK(demoscene::centred(256, 263) == -3);
    }
}
