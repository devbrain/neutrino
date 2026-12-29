//
// Card 5, Sine Plasma: the programs Space cycles; Bas's table plasmas against his Pascal and
// assembler written again, with their tables, retraces and DAC; and the other plasmas' frames
// against their programs'.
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
#include <stdexcept>
#include <vector>

#include <SDL3/SDL.h>
#include <effects/effect_base.hh>
#include <effects/plasma/table_plasma.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/palette.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// A table plasma made to look at: its retraces counted, its tables and memory in reach.
class probe_plasma final : public demoscene::table_plasma {
public:
    explicit probe_plasma(int row_scanlines) : table_plasma(row_scanlines) {}

    using table_plasma::memory;
    using table_plasma::set_dac;
    using table_plasma::stab1;
    using table_plasma::stab2;
    int retraces = 0;

private:
    void retrace() override { ++retraces; }
};

/// Bas van Gaalen's table plasmas, written again from his Pascal and assembler.
struct plasma_program {
    int row_scanlines;                  // the CRTC's maximum scan line, plus one
    int first_column, last_column, first_row, last_row;
    std::uint8_t i1, j1;                // at the start
    int j1_step;
    bool blue_rising;                   // the first ramp's blue x, not x / 2
    bool assembler;                     // PLASMA2's: S2[j] for the row, the bytes wrap at 256
};

/// The program's video memory after @p k retraces: 80 cells a row, the rows the 400 scanlines show.
std::vector <std::uint8_t> plasma_memory(const plasma_program& p, int k) {
    const auto table = [](bool cosine) {
        std::array <int, 256> t{};
        for (int x = 0; x < 256; ++x) {
            const double v = 128.0 * (cosine ? std::cos(2.0 * std::numbers::pi * x / 255.0)
                                             : std::sin(2.0 * std::numbers::pi * x / 255.0));
            t[static_cast <std::size_t>(x)] = (pascal_round(v) + 128) & 0xff;
        }
        return t;
    };
    static const std::array <int, 256> s1 = table(false);
    static const std::array <int, 256> s2 = table(true);
    const auto at = [](const std::array <int, 256>& t, int i) { return t[static_cast <std::size_t>(i)]; };
    const int rows = (400 + p.row_scanlines - 1) / p.row_scanlines;
    std::vector <std::uint8_t> memory(static_cast <std::size_t>(80 * rows), 0);
    const int i1 = (p.i1 - k) & 0xff;
    const int j1 = (p.j1 + p.j1_step * k) & 0xff;
    for (int y = p.first_row; y <= p.last_row; ++y) {
        const int i2 = p.assembler ? at(s1, (y + i1) & 0xff) : at(s1, (y + i1) % 255);
        const int j2 = p.assembler ? at(s2, j1) : at(s1, j1 % 255);
        for (int x = p.first_column; x <= p.last_column; ++x) {
            const int c = p.assembler ? (at(s1, (x + i2) & 0xff) + at(s2, (y + j2) & 0xff)) & 0xff
                                      : ((at(s1, (x + i2) % 255) + at(s2, (y + j2) % 255)) & 0xff) % 255;
            memory[static_cast <std::size_t>(y * 80 + x)] = static_cast <std::uint8_t>(c);
        }
    }
    return memory;
}

/// The program's DAC entry @p c.
neutrino::color plasma_color(const plasma_program& p, int c) {
    if (c == 255) {
        return neutrino::from_vga6(0, 0, 0);    // the BIOS's, which no program sets
    }
    // Ramps up and down: 0-63 and 127-64 the first, 127-190 and 254-191 the second
    const bool second = c >= 127;
    const int x = second ? (c <= 190 ? c - 127 : 254 - c) : (c <= 63 ? c : 127 - c);
    const auto v = [](int n) { return static_cast <std::uint8_t>(n); };
    return second ? neutrino::from_vga6(v(x), v(x / 4), v(x / 2))
                  : neutrino::from_vga6(v(x / 4), v(x / 2), v(p.blue_rising ? x : x / 2));
}

} // namespace

TEST_SUITE("demoscene::effects::plasma") {
    TEST_CASE("Space cycles Bas's five plasmas, Gardhage's, Turpeau's and the gallery's own, each with its texts") {
        launcher_run run({});                   // the canvases need the application
        CHECK(check_variants(5, {"PLASMA1:", "PLASMA:", "PLASMA2:", "PLASMA3:", "PLASMAT:", "plasma2.cpp:", "plasma:",
                                 "The gallery's own"}) == 8);
    }

    TEST_CASE("the tables are Bas's as Pascal stores them: what rounds to 256 wraps to 0") {
        CHECK(probe_plasma::stab1[0] == 128);
        CHECK(probe_plasma::stab1[32] == 219);
        CHECK(probe_plasma::stab1[60] == 255);
        for (const std::size_t x : {61u, 64u, 67u, 191u}) {
            CAPTURE(x);
            CHECK(probe_plasma::stab1[x] == 0);
        }
        CHECK(probe_plasma::stab1[68] == 255);
        CHECK(probe_plasma::stab1[128] == 126);
        CHECK(probe_plasma::stab1[255] == 128);
        for (const std::size_t x : {0u, 3u, 128u, 252u, 255u}) {
            CAPTURE(x);
            CHECK(probe_plasma::stab2[x] == 0);
        }
        CHECK(probe_plasma::stab2[64] == 127);
        CHECK(probe_plasma::stab2[200] == 155);
    }

    TEST_CASE("70 retraces a second, a long frame catching up 8 at most; memory is the rows 400 scanlines show") {
        launcher_run run({});                   // the canvas needs the application
        probe_plasma plasma(7);
        step(plasma, 0.1f);
        CHECK(plasma.retraces == 7);
        step(plasma, 1.0f);
        CHECK(plasma.retraces == 15);
        plasma.memory(79, 57) = 1;              // 57 rows of 7 scanlines, and the one the last shows
        CHECK_THROWS_AS(static_cast <void>(plasma.memory(0, 58)), std::out_of_range);
        CHECK_THROWS_AS(static_cast <void>(plasma.memory(80, 0)), std::out_of_range);
        CHECK_THROWS_AS(static_cast <void>(plasma.memory(-1, 0)), std::out_of_range);
        CHECK_THROWS_AS(static_cast <void>(plasma.memory(0, -1)), std::out_of_range);
        probe_plasma tall(2);
        tall.memory(79, 199) = 1;
        CHECK_THROWS_AS(static_cast <void>(tall.memory(0, 200)), std::out_of_range);
    }

    TEST_CASE("each table plasma shows its program's cells, palette and window, as at one of its retraces") {
        const std::array <plasma_program, 3> programs{{
            {7, 0, 79, 0, 56, 50, 90, 2, true, false},      // PLASMA1
            {5, 5, 74, 20, 50, 50, 90, 1, false, false},    // PLASMA
            {2, 5, 74, 25, 174, 0, 90, 1, false, true},     // PLASMA2
        }};
        launcher_run run({"5"});
        REQUIRE(run.shown() == 5);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        for (std::size_t n = 0; n < programs.size(); ++n) {
            CAPTURE(n);
            const plasma_program& p = programs[n];
            if (n > 0) {
                run.press(SDL_SCANCODE_SPACE);
            }
            run.frames(3);
            const neutrino::image rgb = window_image();
            // The middle of each cell, four pixels wide; the last row's one scanline if cut off
            const int rows = (400 + p.row_scanlines - 1) / p.row_scanlines;
            const auto shown = [&](int x, int y) {
                const int line = std::min(y * p.row_scanlines + p.row_scanlines / 2, 399);
                const std::size_t sx = static_cast <std::size_t>(x * 4 + 2) * rgb.width() / 320;
                const std::size_t sy = (static_cast <std::size_t>(line) * 2 + 1) * rgb.height() / 800;
                return pixel_at(rgb, sx, sy);
            };
            // The retrace pair (i, j) comes round every 256 retraces
            std::optional <int> found;
            for (int k = 0; k < 256 && !found; ++k) {
                const std::vector <std::uint8_t> memory = plasma_memory(p, k);
                bool same = true;
                for (int y = 0; y < rows && same; ++y) {
                    for (int x = 0; x < 80 && same; ++x) {
                        const neutrino::color want = plasma_color(p, memory[static_cast <std::size_t>(y * 80 + x)]);
                        same = same_rgb(want, shown(x, y));
                    }
                }
                if (same) {
                    found = k;
                }
            }
            CHECK(found.has_value());
            // Each cell is one colour, four pixels by its rows' scanlines
            std::size_t mixed = 0;
            for (std::size_t y = 0; y < rgb.height(); ++y) {
                const std::size_t line = y * 400 / rgb.height();
                const std::size_t cell_top = line / static_cast <std::size_t>(p.row_scanlines) *
                                             static_cast <std::size_t>(p.row_scanlines) * rgb.height() / 400;
                for (std::size_t x = 0; x < rgb.width(); ++x) {
                    const std::size_t cell_left = x * 80 / rgb.width() * rgb.width() / 80;
                    if (!same_rgb(pixel_at(rgb, x, y), pixel_at(rgb, cell_left, cell_top))) {
                        ++mixed;
                    }
                }
            }
            CHECK(mixed == 0);
        }
    }

    TEST_CASE("a table plasma's DAC keeps the low 6 bits of the components the program gives it") {
        launcher_run run({});                   // the canvas needs the application
        probe_plasma plasma(7);
        plasma.memory(0, 0) = 5;
        plasma.set_dac(5, 64 + 10, 128 + 20, 255);
        const std::vector <neutrino::color> shot = drawn(run, plasma, {320, 400});
        const neutrino::color dac = neutrino::from_vga6(10, 20, 63);
        CHECK(shot[0].r == dac.r);
        CHECK(shot[0].g == dac.g);
        CHECK(shot[0].b == dac.b);
    }

    TEST_CASE("PLASMA3, PLASMAT, plasma2.cpp and plasma draw what their programs drew; V changes plasma's") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 3);  // PLASMA3
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x3d6afa59}, {250, 0xc17c2dc5}, {492, 0xbeb15629}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 4);  // PLASMAT
            check_frames(run, *effect, 70, {256, 256}, {}, {{1, 0x59b5ec8d}, {140, 0x53073441}, {278, 0xeeddade5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 5);  // plasma2.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x3ae9aeb4}, {300, 0x12cd1dbf}, {599, 0x96eb5f0f}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 6);  // plasma
            check_frames(run, *effect, 70, {320, 200}, {{600, neutrino::key::v}, {1200, neutrino::key::v},
                          {1800, neutrino::key::v}},
                         {{300, 0xeaa54708}, {900, 0x507af3f3}, {1500, 0xe10603d0}, {2399, 0xa38f396e}});
        }
    }
}
