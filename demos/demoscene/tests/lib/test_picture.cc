//
// A picture of 256 colours, and the colours of a 6-bit palette file as a VGA shows them.
//
#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>
#include <pictures/picture.hh>

TEST_SUITE("demoscene::lib::picture") {
    TEST_CASE("read_vga_palette: each entry's 6 bits widened as from_vga6 widens them; a bad file throws") {
        std::vector <std::uint8_t> bytes(768, 0);
        bytes[3] = 63;
        bytes[4] = 32;
        bytes[5] = 1;
        const std::array <neutrino::color, 256> colours = demoscene::read_vga_palette(bytes);
        CHECK(colours[0] == neutrino::color(0, 0, 0));
        CHECK(colours[1] == neutrino::from_vga6(63, 32, 1));
        CHECK(colours[1] == neutrino::color(255, 130, 4));
        bytes[0] = 64;
        CHECK_THROWS_AS(static_cast <void>(demoscene::read_vga_palette(bytes)), std::runtime_error);
        bytes.resize(700);
        CHECK_THROWS_AS(static_cast <void>(demoscene::read_vga_palette(bytes)), std::runtime_error);
    }
}
