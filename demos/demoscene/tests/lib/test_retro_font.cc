//
// The RETRO library's font, put as RETRO_PutPixel puts a pixel.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <text/retro_font.hh>
#include <raster/retro_gfx.hh>

TEST_SUITE("demoscene::lib::retro_font") {
    TEST_CASE("RETRO's font puts its glyphs' set bits, the lowest leftmost, as RETRO_PutPixel puts a pixel") {
        std::vector <std::uint8_t> screen(320 * 240, 0);
        demoscene::retro_font::put_string(screen, "-", 10, 20, 9);
        CHECK(std::ranges::count(screen, std::uint8_t{9}) == 6);
        for (int x = 10; x < 16; ++x) {
            CHECK(screen[static_cast <std::size_t>(23 * 320 + x)] == 9);
        }
        // a glyph a step of 8; past a row's end onto the next
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_font::put_string(screen, " -", 308, 0, 4);
        for (int n = 0; n < 6; ++n) {
            CHECK(screen[static_cast <std::size_t>(3 * 320 + 316 + n)] == 4);
        }
        CHECK(std::ranges::count(screen, std::uint8_t{4}) == 6);

        // RETRO_PutPixel: a row of 320, off its end on the next; nothing off the 240 rows or the buffer
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_gfx::put_pixel(screen, 320, 0, 1);
        demoscene::retro_gfx::put_pixel(screen, -1, 2, 2);
        demoscene::retro_gfx::put_pixel(screen, 0, -1, 3);
        demoscene::retro_gfx::put_pixel(screen, 0, 240, 3);
        demoscene::retro_gfx::put_pixel(screen, -1, 0, 3);
        CHECK(screen[320] == 1);
        CHECK(screen[2 * 320 - 1] == 2);
        CHECK(std::ranges::count(screen, std::uint8_t{3}) == 0);
        std::vector <std::uint8_t> short_screen(320 * 200, 0);
        demoscene::retro_gfx::put_pixel(short_screen, 0, 220, 3);
        demoscene::retro_gfx::put_pixel(short_screen, 319, 199, 5);
        CHECK(std::ranges::count(short_screen, std::uint8_t{3}) == 0);
        CHECK(short_screen.back() == 5);
        std::vector <std::uint8_t> tall_screen(320 * 241, 0);
        demoscene::retro_gfx::put_pixel(tall_screen, 1, 240, 3);
        demoscene::retro_gfx::put_pixel(tall_screen, 320, 239, 5);
        CHECK(std::ranges::count(tall_screen, std::uint8_t{3}) == 0);
        CHECK(tall_screen[240 * 320] == 5);

        // positions past an int's end wrap, as the x86 build's ints do, here onto no pixel
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_font::put_string(screen, "--", 2147483647 - 3, 0, 1);
        demoscene::retro_font::put_string(screen, "-", 0, 2147483647 - 1, 1);
        CHECK(std::ranges::count(screen, std::uint8_t{1}) == 0);

        CHECK_THROWS_AS(demoscene::retro_font::put_string(screen, "a\n", 0, 0, 1), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_font::put_string(screen, "\x80", 0, 0, 1), std::invalid_argument);
        CHECK_NOTHROW(demoscene::retro_font::put_string(screen, " ~\x7f", 0, 0, 1));
    }
}
