//
// The pictures Bas van Gaalen's programs show: PCX and CEL pictures decoded through the engine,
// and the typed constants that hold pictures.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include <pictures/bas_pictures.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::lib::bas_pictures") {
    TEST_CASE("BOTS.PCX decodes to its 320x200 indices and palette") {
        launcher_run run({});
        const demoscene::picture& bots = demoscene::bots_picture();
        CHECK(bots.width == 320);
        CHECK(bots.height == 200);
        REQUIRE(bots.pixels.size() == 64000u);
        CHECK(bots.palette[0] == neutrino::color(0, 0, 0));
        CHECK_THROWS_AS((void) demoscene::decode_picture(std::vector <std::uint8_t>{1, 2, 3, 4}), std::runtime_error);
    }

    TEST_CASE("a picture's rows are read whatever its rows' padding") {
        launcher_run run({});
        // a 3x2 PCX, 8 bits a pixel: its rows are 4 bytes, the last a pad
        std::vector <std::uint8_t> pcx(128, 0);
        pcx[0] = 10;
        pcx[1] = 5;
        pcx[2] = 1;
        pcx[3] = 8;
        pcx[8] = 2;                                     // xmax
        pcx[10] = 1;                                    // ymax
        pcx[65] = 1;                                    // planes
        pcx[66] = 4;                                    // bytes a row
        pcx[68] = 1;
        for (const std::uint8_t v : {1, 2, 3, 0, 4, 5, 6, 0}) {
            pcx.push_back(v);
        }
        pcx.push_back(12);
        for (int i = 0; i < 768; ++i) {
            pcx.push_back(static_cast <std::uint8_t>(i % 256));
        }
        const demoscene::picture picture = demoscene::decode_picture(pcx);
        CHECK(picture.width == 3);
        CHECK(picture.height == 2);
        CHECK(picture.pixels == std::vector <std::uint8_t>{1, 2, 3, 4, 5, 6});
        CHECK(picture.palette[1] == neutrino::color(3, 4, 5));
    }

    TEST_CASE("a CEL is its header's width and height of pixels after its 6-bit palette") {
        launcher_run run({});
        std::vector <std::uint8_t> file(32 + 768 + 6, 0);
        file[0] = 0x19;
        file[1] = 0x91;
        file[2] = 3;                // width
        file[4] = 2;                // height
        file[10] = 8;               // bits a pixel
        file[12] = 6;               // pixels
        file[32 + 3] = 63;          // colour 1 red
        file[32 + 768 + 5] = 9;
        const demoscene::picture picture = demoscene::decode_picture(file);
        CHECK(picture.width == 3);
        CHECK(picture.height == 2);
        CHECK(picture.pixels == std::vector <std::uint8_t>{0, 0, 0, 0, 0, 9});
        CHECK(picture.palette[1].r == 255);
        CHECK(picture.palette[1].g == 0);
        CHECK(picture.palette[2] == neutrino::color(0, 0, 0));
        // not a CEL, another depth, compressed, a size other than width by height, a colour past
        // 6 bits, or the file cut short
        for (const auto& [byte, value] : {std::pair {std::size_t {0}, 0x1a}, std::pair {std::size_t {10}, 9},
                                          std::pair {std::size_t {11}, 1}, std::pair {std::size_t {12}, 5},
                                          std::pair {std::size_t {12}, 7}, std::pair {std::size_t {32 + 4}, 64}}) {
            CAPTURE(byte);
            CAPTURE(value);
            std::vector <std::uint8_t> bad = file;
            bad[byte] = static_cast <std::uint8_t>(value);
            CHECK_THROWS_AS((void) demoscene::decode_picture(bad), std::runtime_error);
        }
        file.pop_back();
        CHECK_THROWS_AS((void) demoscene::decode_picture(file), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::decode_picture(std::span <const std::uint8_t>(file).first(799)),
                        std::runtime_error);
        // the collection's logo, as 3D_STARS shows it
        const demoscene::picture& logo = demoscene::gfxfx2_logo();
        CHECK(logo.width == 101);
        CHECK(logo.height == 21);
        CHECK(logo.pixels.size() == 101u * 21u);
    }

    TEST_CASE("pascal_bytes reads a typed constant's bytes, decimal and $-hexadecimal, past comments in braces") {
        const auto bytes = [](std::string_view text) {
            return std::span(reinterpret_cast <const std::uint8_t*>(text.data()), text.size());
        };
        constexpr std::string_view source =
            "const\n  picture : array[0..3] of byte = (\n  1, $0A, {9, 8} 255,\n  $fF);\n"
            "  spic:array[0..1] of byte=(2,3);\n  pic2 : byte = 4;\n";
        CHECK(demoscene::pascal_bytes(bytes(source), "picture") == std::vector <std::uint8_t>{1, 10, 255, 255});
        CHECK(demoscene::pascal_bytes(bytes(source), "spic") == std::vector <std::uint8_t>{2, 3});
        // within another name, or not before a colon: not the constant
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes(source), "pic"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : byte = 4;"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1, 256);"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1 2);"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1,,2);"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = ();"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1, 2"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1, {2"), "a"), std::runtime_error);
        // the logo STRETCH includes: its 157x41 pixels and 256 colours
        CHECK(demoscene::explorer_logo().width == 157);
        CHECK(demoscene::explorer_logo().height == 41);
        CHECK(demoscene::explorer_logo().pixels.size() == 157u * 41u);
    }
}
