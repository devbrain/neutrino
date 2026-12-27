//
// Tests for load_palette: input validation, the vga6 expansion, and rgb8 passthrough; and
// from_vga6, one colour of that expansion.
//
#include <doctest/doctest.h>

#include <neutrino/video/image/palette.hh>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

using namespace neutrino;

namespace {
    std::vector <std::uint8_t> filled(std::size_t entries, std::uint8_t value) {
        return std::vector <std::uint8_t>(entries * 3, value);
    }
}

TEST_SUITE("neutrino::load_palette") {
    TEST_CASE("rejects an empty table") {
        const std::vector <std::uint8_t> bytes;
        CHECK_THROWS_AS((void)load_palette(bytes, palette_encoding::rgb8), std::runtime_error);
    }

    TEST_CASE("rejects a length that is not a multiple of 3") {
        const std::vector <std::uint8_t> bytes{1, 2, 3, 4};
        CHECK_THROWS_AS((void)load_palette(bytes, palette_encoding::rgb8), std::runtime_error);
    }

    TEST_CASE("accepts exactly 256 entries") {
        const auto bytes = filled(256, 10);
        const palette pal = load_palette(bytes, palette_encoding::rgb8);
        CHECK(pal.size() == 256);
    }

    TEST_CASE("rejects more than 256 entries") {
        const auto bytes = filled(257, 10);
        CHECK_THROWS_AS((void)load_palette(bytes, palette_encoding::rgb8), std::runtime_error);
    }

    TEST_CASE("vga6 rejects a channel above 63") {
        const std::vector <std::uint8_t> bytes{0, 64, 0};
        CHECK_THROWS_AS((void)load_palette(bytes, palette_encoding::vga6), std::runtime_error);
    }

    TEST_CASE("vga6 expands 0..63 to the full 0..255 range") {
        const std::vector <std::uint8_t> bytes{0, 32, 63};
        const palette pal = load_palette(bytes, palette_encoding::vga6);
        CHECK(pal.get_color(0) == color{0, 130, 255, 255});
    }

    TEST_CASE("rgb8 stores channels as-is, opaque, an entry per 3 bytes") {
        const std::vector <std::uint8_t> bytes{12, 200, 255, 0, 64, 128};
        const palette pal = load_palette(bytes, palette_encoding::rgb8);
        CHECK(pal.size() == 2);
        CHECK(pal.get_color(0) == color{12, 200, 255, 255});
        CHECK(pal.get_color(1) == color{0, 64, 128, 255});
    }
}

TEST_SUITE("neutrino::from_vga6") {
    TEST_CASE("each channel is scaled as load_palette scales it, opaque") {
        std::vector <std::uint8_t> bytes;
        for (int v = 0; v <= 63; ++v) {
            bytes.insert(bytes.end(), {static_cast <std::uint8_t>(v), static_cast <std::uint8_t>(63 - v),
                                       static_cast <std::uint8_t>(v / 2)});
        }
        const palette pal = load_palette(bytes, palette_encoding::vga6);
        for (int v = 0; v <= 63; ++v) {
            CAPTURE(v);
            const auto r = static_cast <std::uint8_t>(v);
            const auto g = static_cast <std::uint8_t>(63 - v);
            const auto b = static_cast <std::uint8_t>(v / 2);
            CHECK(from_vga6(r, g, b) == pal.get_color(static_cast <std::size_t>(v)));
        }
        CHECK(from_vga6(0, 32, 63) == color{0, 130, 255, 255});
        CHECK(from_vga6(1, 31, 62) == color{4, 125, 251, 255});
    }

    TEST_CASE("a channel above 63 is refused, whichever it is") {
        CHECK_THROWS_AS((void)from_vga6(64, 0, 0), std::runtime_error);
        CHECK_THROWS_AS((void)from_vga6(0, 64, 0), std::runtime_error);
        CHECK_THROWS_AS((void)from_vga6(0, 0, 255), std::runtime_error);
        CHECK_NOTHROW((void)from_vga6(63, 63, 63));
    }
}
