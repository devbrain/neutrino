//
// The logo and palette of Bas van Gaalen's EFFECT programs.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <pictures/explorer_logo_small.hh>

TEST_SUITE("demoscene::lib::explorer_logo_small") {
    TEST_CASE("the logo and its palette are the EFFECT programs' tables") {
        const auto& logo = demoscene::explorer_logo_small::pixels();
        CHECK(std::vector <std::uint8_t>(logo.begin(), logo.begin() + 8) ==
              std::vector <std::uint8_t>{0, 0, 0, 0, 242, 242, 2, 180});
        CHECK(logo[16] == 180);
        CHECK(logo.back() == 1);
        // the programs' table, read as DAC entries: every byte already 6 bits
        const auto& pal = demoscene::explorer_logo_small::palette();
        using demoscene::dac_color;
        CHECK(pal[0] == dac_color(0, 0, 0));
        CHECK(pal[1] == dac_color(2, 2, 2));
        CHECK(pal[254] == dac_color(52, 52, 52));
        CHECK(pal[255] == dac_color(63, 0, 0));
    }

    TEST_CASE("PutPicture puts each row's columns 1 to 102 one column right of its left, clipped") {
        const auto& logo = demoscene::explorer_logo_small::pixels();
        constexpr int width = demoscene::explorer_logo_small::width;
        constexpr int height = demoscene::explorer_logo_small::height;
        std::vector <std::uint8_t> screen(320 * 200, 7);
        demoscene::explorer_logo_small::put(screen, 110, 150);
        const auto at = [&screen](int x, int y) { return screen[static_cast <std::size_t>(y * 320 + x)]; };
        for (int y = 0; y < height; ++y) {
            CAPTURE(y);
            CHECK(at(110, 150 + y) == 7);                           // column 0 is not put
            for (int x = 1; x <= width; ++x) {
                REQUIRE(at(110 + x, 150 + y) == logo[static_cast <std::size_t>(y * width + x)]);
            }
            CHECK(at(110 + width + 1, 150 + y) == 7);
        }
        CHECK(at(111 + width - 1, 150 + height - 1) == logo.back());   // the one more
        CHECK(at(111, 149) == 7);
        CHECK(at(111, 150 + height) == 7);
        // off the right and the foot: the part on the screen
        std::ranges::fill(screen, std::uint8_t{7});
        demoscene::explorer_logo_small::put(screen, 250, 190);
        CHECK(at(251, 190) == logo[1]);
        CHECK(at(319, 199) == logo[static_cast <std::size_t>(9 * width + 69)]);
        CHECK(at(250, 190) == 7);
    }
}
