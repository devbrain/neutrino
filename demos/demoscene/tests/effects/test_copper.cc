//
// Card 9, Rainbow Copper Bars: the programs Space cycles, COPPER5's scanlines against its Pascal
// written again, the growing bars and their ramps, the coppers' frames against their programs',
// and the gallery's own palette key.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <vector>

#include <SDL3/SDL.h>
#include <effects/copper/copper_ramps.hh>
#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/palette.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// COPPER5's DAC entry 0 for each of the 400 scanlines after @p k retraces, written again from
/// Bas van Gaalen's Pascal.
std::vector <neutrino::color> copper5_scanlines(int k) {
    constexpr int size = 350;
    std::array <int, 256> stab{};
    for (int i = 0; i < 256; ++i) {
        const double v = 105.0 * std::sin(2.0 * std::numbers::pi * i / 255.0);
        stab[static_cast <std::size_t>(i)] = pascal_round(v) + 112;
    }
    std::vector <int> pal(3 * size, 0);
    std::array <int, 3> bartab{0, 25, 50};
    pal[3 * size - 6] = pal[3 * size - 5] = pal[3 * size - 4] = 50;
    pal[3] = pal[4] = pal[5] = 50;
    for (int frame = 0; frame < k; ++frame) {
        std::fill(pal.begin() + 6, pal.begin() + 6 + 3 * size - 13, 0);
        for (std::size_t n = 0; n < 3; ++n) {
            const int line = stab[static_cast <std::size_t>(bartab[n])];
            const auto top = static_cast <std::size_t>(static_cast <int>(n % 3) + 3 * line);
            for (std::size_t i = 0; i < 64; ++i) {
                pal[top + 3 * i] = static_cast <int>(i);
                pal[top + 3 * 64 + 3 * i] = 63 - static_cast <int>(i);
            }
            bartab[n] = 1 + bartab[n] % 255;
        }
    }
    std::vector <neutrino::color> out;
    for (int scanline = 0; scanline < 400; ++scanline) {
        // A line's blue reaches the DAC in the horizontal retrace after it
        const int line = scanline == 0 || scanline > size ? size - 1 : scanline - 1;
        const auto c = [&pal, line](int channel) {
            return static_cast <std::uint8_t>(pal[static_cast <std::size_t>(3 * line + channel)]);
        };
        out.push_back(neutrino::from_vga6(c(0), c(1), c(2)));
    }
    return out;
}

} // namespace

TEST_SUITE("demoscene::effects::copper") {
    TEST_CASE("the growing bars are 1, 2, 3, ... lines high, each from the ramp's first colour") {
        constexpr int expected[] = {0, 0, 1, 0, 1, 2, 0, 1, 2, 3, 0};
        for (int line = 0; line < 11; ++line) {
            CAPTURE(line);
            CHECK(demoscene::growing_band_colour(line) == expected[line]);
        }
        CHECK(demoscene::growing_band_colour(189) == 18);          // COPPER4's last row, in bar 19
        CHECK(demoscene::growing_band_colour(190) == 0);
    }

    TEST_CASE("the copper ramps are COPPER's, COPPER2's and COPPER3's 28 colours") {
        CHECK(demoscene::copper_cyan_ramp.front() == demoscene::dac_color(2, 4, 4));
        CHECK(demoscene::copper_red_ramp[19] == demoscene::dac_color(63, 33, 33));
        CHECK(demoscene::copper_yellow_ramp.back() == demoscene::dac_color(48, 48, 24));
    }

    TEST_CASE("Space cycles Bas's coppers and the gallery's own, each with its formula and description") {
        launcher_run run({});                   // the screens need the application
        CHECK(check_variants(9, {"COPPER5:", "COPPER:", "COPPER4:", "COPPER3 (1995):", "COPPER4 (1995):",
                                 "The gallery's own"})
              == variants_shown{.formulas = 6, .files = 6});
    }

    TEST_CASE("COPPER5 sets DAC entry 0 on each scanline as the program does at one of its retraces") {
        launcher_run run({"9"});
        REQUIRE(run.shown() == 9);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        run.frames(3);
        const std::vector <neutrino::color> shown = window_shot({1, 400});   // down the middle
        // The bars come round every 255 retraces
        std::optional <int> found;
        for (int k = 1; k <= 255 && !found; ++k) {
            const std::vector <neutrino::color> want = copper5_scanlines(k);
            if (std::equal(want.begin(), want.end(), shown.begin(), same_rgb)) {
                found = k;
            }
        }
        CHECK(found.has_value());
        // The grey lines above and below the bars, on scanlines 2 and 349
        const neutrino::color grey = neutrino::from_vga6(50, 50, 50);
        CHECK(same_rgb(shown[2], grey));
        CHECK(same_rgb(shown[349], grey));
    }

    TEST_CASE("P, not Space, changes the gallery's own palette: Space is the card's") {
        launcher_run run({"9"});
        REQUIRE(run.shown() == 9);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        for (int i = 0; i < 5; ++i) {
            run.press(SDL_SCANCODE_SPACE);      // to the gallery's own
        }
        // The metallic copper theme has no blue bars; the neon theme that P shows has
        const auto blue = [] {
            const neutrino::image rgb = window_image();
            std::size_t n = 0;
            for (std::size_t y = 0; y < rgb.height(); ++y) {
                for (std::size_t x = 0; x < rgb.width(); ++x) {
                    const neutrino::color c = pixel_at(rgb, x, y);
                    n += c.b > c.r + 60 && c.b > 100;
                }
            }
            return n;
        };
        run.frames(3);
        CHECK(blue() == 0);
        run.press(SDL_SCANCODE_P);
        run.frames(3);
        CHECK(blue() > 0);
        CHECK(run.shown() == 9);
    }

    TEST_CASE("COPPER, COPPER2, COPPER3 and COPPER4 draw what their programs drew; T moves to the next") {
        launcher_run run({});
        // COPPER's three were checked scanline by scanline against the colours the emulated PC's
        // DAC took; these are the port's frames
        const std::array <std::array <frame_hash, 2>, 3> coppers{{
            {{{1, 0xc03fd3e5}, {90, 0x81756cc5}}},
            {{{1, 0x3e08e55d}, {90, 0x0f06e4c5}}},
            {{{1, 0x94843c25}, {90, 0xbb59d3c5}}},
        }};
        for (std::size_t program = 0; program < coppers.size(); ++program) {
            CAPTURE(program);
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(9, 1);  // COPPER
            for (std::size_t i = 0; i < program; ++i) {
                step(*effect, 0.0f, neutrino::key::t);
            }
            check_frames(run, *effect, 70, {640, 400}, {}, {coppers[program].begin(), coppers[program].end()});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(9, 2);  // COPPER4
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x82b39363}, {12, 0x82b39363}, {22, 0x82b39363}});
        }
    }

    // Each frame of the two was compared pixel for pixel with what the programs' reference runs
    // give, their cells, attributes and DAC, the copper's entries taken scanline by scanline: all
    // 559 of GFXFX2's COPPER3 and all 552 of its COPPER4 matched; these are the port's frames
    TEST_CASE("GFXFX2's COPPER3 and COPPER4 set their scanlines as their programs did") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(9, 3);  // COPPER3 (1995)
            check_frames(run, *effect, 70, {640, 400}, {}, {{1, 0x42686685}, {128, 0x92275885}, {558, 0x49bbb7c5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(9, 4);  // COPPER4 (1995)
            check_frames(run, *effect, 70, {640, 400}, {}, {{1, 0x8c682f4c}, {128, 0x67b03302}, {551, 0x48b6edcb}});
        }
    }
}
