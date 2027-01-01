//
// Card 19, Spiral & Twister: the programs Space cycles, SPIRAL and SCR_SPRL against their Pascal
// written again, the twisters' frames against their programs', and the gallery's own mode key.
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
#include <span>
#include <string_view>
#include <vector>

#include <SDL3/SDL.h>
#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/text/font.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// Mode 13h's video memory, a byte a pixel, 320 to a row.
using mode13h_memory = std::vector <std::uint8_t>;

/// SPIRAL, written again from Bas van Gaalen's Pascal: what one retrace of the program does.
class spiral_program {
public:
    spiral_program() : m_font(neutrino::bios_font_rows(neutrino::bios_font::cga_8x8)) {
        for (int i = 0; i <= 320; ++i) {
            const double a = i * 5.0 * std::numbers::pi / 320.0;
            m_sin[static_cast <std::size_t>(i)] = pascal_round(std::sin(a) * 22) + 22;
            m_col[static_cast <std::size_t>(i)] = std::cos(a) <= 1e-9 ? 3 : 11;    // 0 at the quarter periods
        }
    }
    void retrace(mode13h_memory& mem) {
        constexpr std::string_view txt = "HOWDY FOLKS, THIS SEEMS TO WORK...         ";
        std::rotate(m_chr.begin(), m_chr.begin() + 1, m_chr.end());
        m_chr[320] = m_font[8 * static_cast <std::size_t>(txt[m_pos - 1]) + m_row];
        for (std::size_t j = 1; j <= 312; ++j) {
            for (std::size_t k = 0; k < 8; ++k) {
                mem[static_cast <std::size_t>(146 + m_sin[j]) * 320 + j + k] =
                    (m_chr[j] & (128u >> k)) ? m_col[j] : std::uint8_t{0};
            }
        }
        if (++m_row == 8) {
            m_row = 0;
            m_pos = m_pos + 1 == txt.size() ? 1 : m_pos + 1;
        }
    }

private:
    std::span <const std::uint8_t> m_font;
    std::array <int, 321> m_sin{};
    std::array <std::uint8_t, 321> m_col{};
    std::array <std::uint8_t, 321> m_chr{};
    std::size_t m_pos = 1;
    std::size_t m_row = 0;
};

/// SCR_SPRL, written again from Bas van Gaalen's Pascal: what one retrace of the program does.
class scr_sprl_program {
public:
    scr_sprl_program() : m_font(neutrino::bios_font_rows(neutrino::bios_font::cga_8x8)) {
        for (int i = 0; i < 256; ++i) {
            const double a = i * 4.0 * std::numbers::pi / 255.0;
            m_stab[static_cast <std::size_t>(i)] = pascal_round(std::sin(a) * 20) + 50;
            m_ctab[static_cast <std::size_t>(i)] = std::cos(a) > 0 ? 11 : 3;
        }
    }
    void retrace(mode13h_memory& mem) {
        constexpr std::string_view txt = " Howdy folks, this is a scroll like in the Amiga days...   ";
        if (m_line == 0) {
            m_ch = m_idx == 0 ? txt.size() : static_cast <unsigned char>(txt[m_idx - 1]);   // txt[0]: its length
            m_idx = 1 + m_idx % txt.size();
        }
        std::rotate(m_bitmap.begin(), m_bitmap.begin() + 1, m_bitmap.end());
        m_bitmap[319] = m_font[m_ch * 8 + m_line];
        const auto at = [this](std::size_t x) { return (x + m_j) % 255; };
        for (std::size_t x = 0; x <= 311; ++x) {
            for (std::size_t i = 0; i < 8; ++i) {
                mem[static_cast <std::size_t>(m_stab[at(x)]) * 320 + x + i] = 0;
            }
        }
        m_j = (m_j + 255) % 256;
        for (std::size_t x = 0; x <= 311; ++x) {
            for (std::size_t i = 0; i < 8; ++i) {
                mem[static_cast <std::size_t>(m_stab[at(x)]) * 320 + x + i] =
                    ((m_bitmap[x] << i) & 128) ? m_ctab[at(x)] : std::uint8_t{0};
            }
        }
        m_line = (m_line + 1) % 8;
    }

private:
    std::span <const std::uint8_t> m_font;
    std::array <int, 256> m_stab{};
    std::array <std::uint8_t, 256> m_ctab{};
    std::array <std::uint8_t, 320> m_bitmap{};
    std::size_t m_idx = 0;
    std::size_t m_j = 0;
    std::size_t m_ch = 0;
    std::size_t m_line = 0;
};

/// The retraces after which @p program's memory shows as @p shown, in the BIOS's palette; none
/// within @p most.
template <typename Program>
std::optional <int> retraces_shown(const std::vector <neutrino::color>& shown, int most) {
    Program program;
    mode13h_memory mem(320 * 200, 0);
    const neutrino::color colours[] = {neutrino::from_vga6(0, 0, 0), neutrino::from_vga6(0, 42, 42),
                                       neutrino::from_vga6(21, 63, 63)};
    const auto colour = [&colours](std::uint8_t index) { return colours[index == 0 ? 0 : index == 3 ? 1 : 2]; };
    for (int k = 1; k <= most; ++k) {
        program.retrace(mem);
        bool same = true;
        for (std::size_t i = 0; i < mem.size() && same; ++i) {
            same = same_rgb(colour(mem[i]), shown[i]);
        }
        if (same) {
            return k;
        }
    }
    return std::nullopt;
}

} // namespace

TEST_SUITE("demoscene::effects::spiral_twister") {
    TEST_CASE("Space cycles SPIRAL, SCR_SPRL, twister2.cpp, twister and the gallery's own, each with its texts") {
        launcher_run run({});                   // the canvas needs the application
        CHECK(check_variants(19, {"SPIRAL:", "SCR_SPRL:", "twister2.cpp:", "twister:", "The gallery's own"})
              == variants_shown{.formulas = 5, .files = 5});
    }

    TEST_CASE("SPIRAL and SCR_SPRL draw what their programs draw, as at one of their retraces") {
        launcher_run run({"19"});
        REQUIRE(run.shown() == 19);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        // The text comes in. The launcher runs at most 5 steps of 1/120 s a frame, so 92 frames are
        // at most 268 retraces: the searches below reach far past them.
        run.frames(90);
        const std::optional <int> spiral = retraces_shown <spiral_program>(window_shot({320, 200}), 1000);
        CHECK(spiral.has_value());
        run.press(SDL_SCANCODE_SPACE);
        run.frames(90);
        const std::optional <int> scr_sprl = retraces_shown <scr_sprl_program>(window_shot({320, 200}), 1000);
        CHECK(scr_sprl.has_value());
        // Late enough for the text to show: more than the 8 retraces a glyph takes to come in
        CHECK(spiral.value_or(0) > 40);
        CHECK(scr_sprl.value_or(0) > 40);
    }

    TEST_CASE("M, not Space, changes the gallery's own mode: Space is the card's") {
        launcher_run run({"19"});
        REQUIRE(run.shown() == 19);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        for (int i = 0; i < 4; ++i) {
            run.press(SDL_SCANCODE_SPACE);      // on to the gallery's own
        }
        // The twisting column leaves the screen's left and right sixths black; the polar spiral does not
        const auto lit_at_sides = [] {
            const std::vector <neutrino::color> shot = window_shot({320, 200});
            std::size_t n = 0;
            for (std::size_t y = 0; y < 200; ++y) {
                for (std::size_t x = 0; x < 320; ++x) {
                    const neutrino::color& c = shot[y * 320 + x];
                    n += (x < 53 || x >= 267) && c.r + c.g + c.b > 96;
                }
            }
            return n;
        };
        run.frames(3);
        CHECK(lit_at_sides() == 0);
        run.press(SDL_SCANCODE_M);
        run.frames(3);
        CHECK(lit_at_sides() > 1000);
        CHECK(run.shown() == 19);
    }

    TEST_CASE("twister2.cpp and twister draw what their programs drew; T changes twister's") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(19, 2);  // twister2.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x05791877}, {300, 0x60fa7c79}, {599, 0xbb8f920b}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(19, 3);  // twister
            check_frames(run, *effect, 70, {320, 200}, {{800, neutrino::key::t}, {1600, neutrino::key::t}},
                         {{400, 0x60f548be}, {1200, 0x89b9efdf}, {2399, 0x4a014fe7}});
        }
    }
}
