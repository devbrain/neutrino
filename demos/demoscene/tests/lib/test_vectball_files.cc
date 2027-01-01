//
// VECTBALL's files: its forms, its balls' bitmaps and its logo, each number a 16-bit Integer, low
// byte first.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <pictures/vectball_files.hh>

namespace {
    using bytes = std::vector <std::uint8_t>;

    void put_integer(bytes& b, int v) {
        b.push_back(static_cast <std::uint8_t>(v & 0xff));
        b.push_back(static_cast <std::uint8_t>((v >> 8) & 0xff));
    }
}

TEST_SUITE("demoscene::lib::vectball_files") {
    TEST_CASE("read_form: the count, 48, then each ball's x, y and z, negative ones among them") {
        bytes file;
        put_integer(file, 48);
        for (int i = 0; i < 48; ++i) {
            put_integer(file, i);
            put_integer(file, -i);
            put_integer(file, 100 + i);
        }
        const demoscene::vectball::form f = demoscene::vectball::read_form(file);
        CHECK(f[0].x == 0);
        CHECK(f[5].x == 5);
        CHECK(f[5].y == -5);
        CHECK(f[47].z == 147);
        file[0] = 47;
        CHECK_THROWS_AS(static_cast <void>(demoscene::vectball::read_form(file)), std::runtime_error);
        file[0] = 48;
        file.pop_back();
        CHECK_THROWS_AS(static_cast <void>(demoscene::vectball::read_form(file)), std::runtime_error);
    }

    TEST_CASE("read_balls: the 11 bitmaps' pixels one after another, each 16x16 after its size") {
        bytes file;
        for (int s = 0; s < 11; ++s) {
            put_integer(file, 16);
            put_integer(file, 16);
            file.insert(file.end(), 256, static_cast <std::uint8_t>(s + 1));
        }
        const std::vector <std::uint8_t> pixels = demoscene::vectball::read_balls(file);
        REQUIRE(pixels.size() == 11u * 256u);
        CHECK(pixels[0] == 1);
        CHECK(pixels[255] == 1);
        CHECK(pixels[256] == 2);
        CHECK(pixels[10 * 256] == 11);
        file[260] = 15;                     // the second bitmap 15 wide
        CHECK_THROWS_AS(static_cast <void>(demoscene::vectball::read_balls(file)), std::runtime_error);
        file[260] = 16;
        file.pop_back();
        CHECK_THROWS_AS(static_cast <void>(demoscene::vectball::read_balls(file)), std::runtime_error);
    }

    TEST_CASE("read_logo: the columns in whole groups of four, each row's last ones left out") {
        bytes file;
        put_integer(file, 6);
        put_integer(file, 2);
        for (std::uint8_t p = 1; p <= 12; ++p) {
            file.push_back(p);
        }
        const demoscene::picture logo = demoscene::vectball::read_logo(file);
        CHECK(logo.width == 4);
        CHECK(logo.height == 2);
        CHECK(logo.pixels == bytes{1, 2, 3, 4, 7, 8, 9, 10});
        file.pop_back();
        CHECK_THROWS_AS(static_cast <void>(demoscene::vectball::read_logo(file)), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(demoscene::vectball::read_logo(bytes{4, 0})), std::runtime_error);
    }
}
