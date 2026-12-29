//
// The logo and palette of Bas van Gaalen's EFFECT programs.
//
#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

#include <assets/bas_logo.hh>

TEST_SUITE("demoscene::lib::bas_logo") {
    TEST_CASE("the logo and its palette are the EFFECT programs' tables") {
        const auto& logo = demoscene::bas_logo::pixels();
        CHECK(std::vector <std::uint8_t>(logo.begin(), logo.begin() + 8) ==
              std::vector <std::uint8_t>{0, 0, 0, 0, 242, 242, 2, 180});
        CHECK(logo[16] == 180);
        CHECK(logo.back() == 1);
        // the programs' table, read as DAC entries: every byte already 6 bits
        const auto& pal = demoscene::bas_logo::palette();
        using demoscene::dac_color;
        CHECK(pal[0] == dac_color(0, 0, 0));
        CHECK(pal[1] == dac_color(2, 2, 2));
        CHECK(pal[254] == dac_color(52, 52, 52));
        CHECK(pal[255] == dac_color(63, 0, 0));
    }
}
