//
// Michael Abrash's X-Sharp colours: ModelColorToColorIndex, IntensityAdjustColor and the palette
// InitializePalette sets.
//
#include <doctest/doctest.h>

#include <array>

#include <screen/display.hh>
#include <screen/xsharp_color.hh>

using namespace demoscene;

TEST_SUITE("demoscene::lib::xsharp_color") {
    TEST_CASE("a pure primary takes its own 64 entries, every other colour its 2-2-2 mix") {
        CHECK(xsharp_color_index({0, 0, 0}) == 192);
        CHECK(xsharp_color_index({0, 0, 255}) == 255);
        CHECK(xsharp_color_index({0, 26, 0}) == 134);
        CHECK(xsharp_color_index({4, 0, 0}) == 65);
        CHECK(xsharp_color_index({255, 255, 255}) == 63);
        CHECK(xsharp_color_index({128, 64, 0}) == 0x24);
        CHECK(xsharp_color_index({0, 200, 200}) == 15);
        CHECK(xsharp_color_index({255, 255, 0}) == 60);
    }

    TEST_CASE("a colour lit takes each component times its intensity, rounded, held to 255") {
        // white under DEMO1's ambient light, green 0.1: 255 · 6554 / 65536 = 25.5 and a bit
        CHECK(xsharp_lit({255, 255, 255}, {0, 6554, 0}).green == 26);
        CHECK(xsharp_lit({255, 255, 255}, {0, 6554, 0}).red == 0);
        CHECK(xsharp_lit({200, 0, 0}, {2 * 65536, 0, 0}).red == 255);
        // halves up
        CHECK(xsharp_lit({1, 1, 0}, {32768, 32767, 0}).red == 1);
        CHECK(xsharp_lit({1, 1, 0}, {32768, 32767, 0}).green == 0);
    }

    TEST_CASE("the palette holds the 64 mixes at four levels, then 64 levels of red, green and blue") {
        const std::array <dac_color, 256> p = xsharp_palette();
        CHECK(p[0] == dac_color(0, 0, 0));
        CHECK(p[27] == dac_color(39, 53, 63));
        CHECK(p[63] == dac_color(63, 63, 63));
        CHECK(p[64] == dac_color(0, 0, 0));
        CHECK(p[65] == dac_color(10, 0, 0));
        CHECK(p[127] == dac_color(63, 0, 0));
        CHECK(p[129] == dac_color(0, 10, 0));
        CHECK(p[160] == dac_color(0, 47, 0));
        CHECK(p[255] == dac_color(0, 0, 63));
    }
}
