//
// Card 5, Sine Plasma: the programs Space cycles; Bas's table plasmas against his Pascal and
// assembler written again, with their tables; and the other plasmas' frames against their
// programs', ADVISORY's in text mode and after End.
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
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <gallery/effect_base.hh>
#include <effects/plasma/table_plasma.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/palette.hh>
#include <screen/display.hh>
#include <screen/screen.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

using demoscene::table_plasma::sine_table;
using demoscene::table_plasma::cosine_table;

/// Bas van Gaalen's table plasmas, written again from his Pascal and assembler.
struct plasma_program {
    int row_scanlines;                  // the CRTC's maximum scan line, plus one
    int first_column, last_column, first_row, last_row;
    std::uint8_t x_phase, y_phase;      // at the start
    int y_phase_step;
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
    const int x_phase = (p.x_phase - k) & 0xff;
    const int y_phase = (p.y_phase + p.y_phase_step * k) & 0xff;
    for (int y = p.first_row; y <= p.last_row; ++y) {
        const int x_shift = p.assembler ? at(s1, (y + x_phase) & 0xff) : at(s1, (y + x_phase) % 255);
        const int y_shift = p.assembler ? at(s2, y_phase) : at(s1, y_phase % 255);
        for (int x = p.first_column; x <= p.last_column; ++x) {
            const int c = p.assembler ? (at(s1, (x + x_shift) & 0xff) + at(s2, (y + y_shift) & 0xff)) & 0xff
                                      : ((at(s1, (x + x_shift) % 255) + at(s2, (y + y_shift) % 255)) & 0xff) % 255;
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
    TEST_CASE("Space cycles Bas's five plasmas, Gardhage's, Turpeau's, Vollmer's and the gallery's own, with texts") {
        launcher_run run({});                   // the canvases need the application
        CHECK(check_variants(5, {"PLASMA1:", "PLASMA:", "PLASMA2:", "PLASMA3:", "PLASMAT:", "plasma2.cpp:", "plasma:",
                                 "ADVISORY:", "The gallery's own"}) == variants_shown{.formulas = 9, .files = 9});
    }

    TEST_CASE("the tables are Bas's as Pascal stores them: what rounds to 256 wraps to 0") {
        CHECK(sine_table[0] == 128);
        CHECK(sine_table[32] == 219);
        CHECK(sine_table[60] == 255);
        for (const std::size_t x : {61u, 64u, 67u, 191u}) {
            CAPTURE(x);
            CHECK(sine_table[x] == 0);
        }
        CHECK(sine_table[68] == 255);
        CHECK(sine_table[128] == 126);
        CHECK(sine_table[255] == 128);
        for (const std::size_t x : {0u, 3u, 128u, 252u, 255u}) {
            CAPTURE(x);
            CHECK(cosine_table[x] == 0);
        }
        CHECK(cosine_table[64] == 127);
        CHECK(cosine_table[200] == 155);
    }

    TEST_CASE("draw_table_plasma: (S1[x + S1[y + i]] + S2[y + S1[j]]) mod 255 in the cells, the rest kept") {
        demoscene::screen screen = demoscene::screen::create(demoscene::unchained_80x400);
        screen.clear(7);
        demoscene::table_plasma::draw_table_plasma(screen, {5, 20, 70, 31}, 50, 90);
        const auto at = [](const std::array <std::uint8_t, 256>& t, int n) {
            return t[static_cast <std::size_t>(n % 255)];
        };
        const auto cell = [&at](int x, int y, int i, int j) {
            const auto c = static_cast <std::uint8_t>(at(sine_table, x + at(sine_table, y + i))
                                                      + at(cosine_table, y + at(sine_table, j)));
            return static_cast <std::uint8_t>(c % 255);
        };
        for (const auto& [x, y] : {std::pair{5, 20}, std::pair{40, 33}, std::pair{74, 50}}) {
            CAPTURE(x);
            CAPTURE(y);
            CHECK(screen.get_index(x, y) == cell(x, y, 50, 90));
        }
        CHECK(screen.get_index(4, 20) == 7);
        CHECK(screen.get_index(75, 20) == 7);
        CHECK(screen.get_index(5, 19) == 7);
        CHECK(screen.get_index(5, 51) == 7);
    }

    TEST_CASE("three_sine_palette: 32 + 31 sin in Turbo Pascal's Reals, peaking at 62 and bottoming at 2") {
        const demoscene::dac_palette p = demoscene::table_plasma::three_sine_palette(3);
        CHECK(p[0].r == 32);
        CHECK(p[0].g == 32);
        CHECK(p[0].b == 62);
        CHECK(p[64].r == 62);
        CHECK(p[192].r == 2);
        CHECK(p[32].g == 62);
        CHECK(p[96].g == 2);
        const demoscene::dac_palette four = demoscene::table_plasma::three_sine_palette(4);
        CHECK(four[32].b == 2);
        CHECK(four[64].b == 62);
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

    TEST_CASE("PLASMA3, PLASMA2, PLASMAT, plasma2.cpp and plasma draw what their programs drew; V changes plasma's") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 3);  // PLASMA3
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x3d6afa59}, {250, 0xc17c2dc5}, {492, 0xbeb15629}});
        }
        {
            // P starts PLASMA2 at once, its frames from its start on, and again PLASMA3
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 3);
            check_frames(run, *effect, 70, {320, 200}, {{0, neutrino::key::p}, {540, neutrino::key::p}},
                         {{1, 0x6cb21b3d}, {270, 0xb0886961}, {539, 0x0958e25d}, {541, 0x3d6afa59}});
        }
        {
            // Enter in PLASMA2 starts PLASMA2 again
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 3);
            check_frames(run, *effect, 70, {320, 200}, {{0, neutrino::key::p}, {100, neutrino::key::return_key}},
                         {{1, 0x6cb21b3d}, {101, 0x6cb21b3d}});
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

    TEST_CASE("ADVISORY draws what its program drew in text mode, a pass every two retraces; Enter starts it again") {
        // Compared over the reference run's 443 retraces after its intro, the port matched each
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 7);
            check_frames(run, *effect, 70, {640, 400}, {{300, neutrino::key::return_key}},
                         {{0, 0xdc0680a5}, {2, 0x1be80ee5}, {200, 0x96593505}, {300, 0xdc0680a5},
                          {302, 0x1be80ee5}});
        }
        // Enter in the starfield starts the plasma again too
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 7);
        check_frames(run, *effect, 70, {640, 400}, {{144, neutrino::key::end}, {200, neutrino::key::return_key}},
                     {{200, 0xdc0680a5}, {202, 0x1be80ee5}});
    }

    TEST_CASE("ADVISORY's End goes on to its starfield after the plasma's next pass, on either of its retraces") {
        // Compared with End at four retraces in a row, the port matched every frame the runs had;
        // by frame 690 j has come round to 0 twice and j3 down to 128, so the sine's steps have
        // been read at entry 0, the author's own 3
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 7);
            check_frames(run, *effect, 70, {320, 200}, {{144, neutrino::key::end}},
                         {{144, 0xf5caf5c5}, {145, 0xb92317e6}, {200, 0xe365a42e}, {279, 0x1e749205},
                          {690, 0xd75b3cd0}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 7);
            check_frames(run, *effect, 70, {320, 200}, {{145, neutrino::key::end}},
                         {{146, 0xf5caf5c5}, {200, 0x62a8d5b7}, {262, 0xc0762194}});
        }
    }
}
