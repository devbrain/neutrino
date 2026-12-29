//
// The logo and palette of Bas van Gaalen's EFFECT programs.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include <bas_logo.hh>

TEST_SUITE("demoscene::lib::bas_logo") {
    TEST_CASE("the logo and its palette are the EFFECT programs' tables") {
        const auto& logo = demoscene::bas_logo::pixels();
        CHECK(std::vector <std::uint8_t>(logo.begin(), logo.begin() + 8) ==
              std::vector <std::uint8_t>{0, 0, 0, 0, 242, 242, 2, 180});
        CHECK(logo[16] == 180);
        CHECK(logo.back() == 1);
        const auto& pal = demoscene::bas_logo::palette();
        CHECK(std::vector <std::uint8_t>(pal.begin(), pal.begin() + 6) == std::vector <std::uint8_t>{0, 0, 0, 2, 2, 2});
        CHECK(std::vector <std::uint8_t>(pal.end() - 6, pal.end()) == std::vector <std::uint8_t>{52, 52, 52, 63, 0, 0});
        CHECK(std::ranges::all_of(pal, [](std::uint8_t c) { return c < 64; }));
    }
}
