//
// The picture Stefan Ohrhallinger's TEXTURE shows: KEWLAARD.SPR's pixels with KEWLAARD.PAL's
// colours.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <span>

#include <pictures/aardvark_picture.hh>
#include <neutrino/video/image/palette.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::lib::aardvark_picture") {
    TEST_CASE("KEWLAARD.SPR's size words are its last column and row; its pixels follow, and the palette is 6-bit") {
        const demoscene::picture& p = demoscene::aardvark_picture();
        CHECK(p.width == 320);
        CHECK(p.height == 200);
        REQUIRE(p.pixels.size() == 64000u);
        CHECK(fnv1a(std::span <const std::uint8_t>(p.pixels)) == 0x97be64b9u);
        CHECK(p.pixels[0] == 0);
        CHECK(p.pixels[100 * 320 + 160] == 247);
        CHECK(p.palette[0] == neutrino::color(0, 0, 0));
        CHECK(p.palette[247] == neutrino::from_vga6(18, 18, 18));
        CHECK(p.palette[255] == neutrino::color(255, 255, 255));
        CHECK(&demoscene::aardvark_picture() == &p);     // decoded once
    }
}
