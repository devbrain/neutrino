//
// Card 58, Dwitter One-Liners: each dweet's frames against the sample's, their order, and the
// dwitter base.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <vector>

#include <effects/dwitter/dwitter_program.hh>
#include <gallery/effect_base.hh>
#include <neutrino/video/color.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// A dweet that runs what a test gives it, and opens the dwitter base to the test.
class probe_dweet final : public demoscene::dwitter_program {
public:
    using dwitter_program::R;
    using dwitter_program::to_int;
    using dwitter_program::to_u8;

    /// fill_rect on a canvas @p canvas_width wide, in @p style.
    void rect(float x, float y, float w, float h, std::uint8_t style = 255, int canvas_width = 1920) {
        c.width = canvas_width;
        fill_style = style;
        fill_rect(x, y, w, h);
    }
    [[nodiscard]] std::span <std::uint8_t> pixels() noexcept { return screen().pixels(); }
    [[nodiscard]] float arf_value() const noexcept { return arf; }

    std::function <void(probe_dweet&)> draw;
    std::vector <float> times;

private:
    void dweet(float t) override {
        times.push_back(t);
        if (draw) {
            draw(*this);
        }
    }
};

} // namespace

TEST_SUITE("demoscene::effects::dwitter") {
    // The hashes are of Turpeau's dwitter sample's frames, built from his source on a fixed clock
    // of 70 Hz, its dweet chosen from the start; none is a black screen.
    TEST_CASE("each dweet draws what the sample drew from its start") {
        struct dweet_frames {
            int variant;
            std::array <frame_hash, 3> frames;
        };
        const std::array <dweet_frames, 27> dweets{{
            {0, {{{1, 0x63a4dbe6}, {150, 0x8112244d}, {299, 0x27ce2b4e}}}},  // u26
            {1, {{{1, 0xdd7e456c}, {150, 0xcc486c32}, {299, 0x2c7e3d6e}}}},  // u00
            {2, {{{1, 0xca20cc40}, {150, 0x62c23844}, {299, 0xbb207915}}}},  // u01
            {3, {{{1, 0x96bdd4da}, {150, 0x253435cc}, {299, 0xf23955be}}}},  // u02
            {4, {{{1, 0xa3dabc05}, {150, 0xa9590430}, {299, 0xfe3979c9}}}},  // u03
            {5, {{{1, 0x8e1695c5}, {150, 0xe75ba003}, {299, 0xe7272afb}}}},  // u04
            {6, {{{1, 0x7c0c875f}, {150, 0x98f57c45}, {299, 0xfa3fa1e7}}}},  // u05
            {7, {{{1, 0xe884519d}, {150, 0x8105b93f}, {299, 0xf273b74f}}}},  // u06
            {8, {{{1, 0x6f405ae6}, {150, 0x321d8653}, {299, 0x3611bc76}}}},  // u07
            {9, {{{1, 0x5373646a}, {150, 0x3be8cfb4}, {299, 0x26b5a179}}}},  // u08
            {10, {{{1, 0x6030ed53}, {150, 0x64812d00}, {299, 0xc38e3011}}}},  // u09
            {11, {{{1, 0x326b29a4}, {150, 0x3033d268}, {299, 0x6bfe81da}}}},  // u10
            {12, {{{1, 0x6f5c5177}, {150, 0x7935ba8b}, {299, 0x7e34dd6f}}}},  // u11
            {13, {{{1, 0xfe24602c}, {150, 0x45ddd113}, {299, 0x6a25524b}}}},  // u12
            {14, {{{1, 0x42be4871}, {150, 0xf1e11e29}, {299, 0x9f7bf459}}}},  // u13
            {15, {{{1, 0xf3d2c6fb}, {150, 0xd9634cdc}, {299, 0x0556e094}}}},  // u14
            {16, {{{1, 0x3e25a32a}, {150, 0x560dcfc1}, {299, 0x21d5c99a}}}},  // u15
            {17, {{{1, 0xd85c1955}, {150, 0xb439e550}, {299, 0x120a9759}}}},  // uu16
            {18, {{{1, 0xa5854aba}, {150, 0x52ba3290}, {299, 0x9f7460c6}}}},  // u17
            {19, {{{1, 0xa4882ed5}, {150, 0x9737544b}, {299, 0x87f128a4}}}},  // u18
            {20, {{{1, 0xa132fc4c}, {150, 0xf4de350a}, {299, 0x35798220}}}},  // u19
            {21, {{{1, 0x5d4a9d76}, {150, 0xeab8e489}, {299, 0x7d675f5e}}}},  // u20
            {22, {{{1, 0x265bd7b9}, {150, 0x15e98b59}, {299, 0x19801518}}}},  // u21
            {23, {{{1, 0x97d6319a}, {150, 0x067d8fe8}, {299, 0xbb183b2d}}}},  // u22
            {24, {{{36, 0x8fb58093}, {150, 0xafd7d3ee}, {271, 0xb1d189bd}}}},  // u23
            {25, {{{1, 0x1534bded}, {150, 0x19106c77}, {299, 0x75b437f7}}}},  // u24
            {26, {{{1, 0xcd24248c}, {150, 0x4035554d}, {299, 0xc6223866}}}},  // u25
        }};
        launcher_run run({});
        for (const dweet_frames& dweet : dweets) {
            CAPTURE(dweet.variant);
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(58, dweet.variant);
            check_frames(run, *effect, 70, {320, 200}, {}, {dweet.frames.begin(), dweet.frames.end()});
        }
        // u13's second ball starts over where t mod 12 does, 12 seconds in
        const std::unique_ptr <demoscene::effect_base> two_metaballs = make_variant(58, 14);
        check_frames(run, *two_metaballs, 70, {320, 200}, {}, {{850, 0xfa4e5689}});
    }

    TEST_CASE("Space shows the 27 dweets in the sample's order, each its own description") {
        launcher_run run({});
        const variants_shown shown = check_variants(
            58, {"dwitter u26", "dwitter u00", "dwitter u01", "dwitter u02", "dwitter u03", "dwitter u04",
                 "dwitter u05", "dwitter u06", "dwitter u07", "dwitter u08", "dwitter u09", "dwitter u10",
                 "dwitter u11", "dwitter u12", "dwitter u13", "dwitter u14", "dwitter u15", "dwitter uu16",
                 "dwitter u17", "dwitter u18", "dwitter u19", "dwitter u20", "dwitter u21", "dwitter u22",
                 "dwitter u23", "dwitter u24", "dwitter u25"});
        CHECK(shown == variants_shown{.formulas = 27, .files = 27});
    }

    TEST_CASE("the dwitter base converts as x86 does and fills the canvas's rectangles as the sample's fillRect") {
        // in constant expressions, where a conversion past an int's range would not compile
        static_assert(probe_dweet::to_int(2147483648.0) == -2147483647 - 1);
        static_assert(probe_dweet::to_int(-2147483649.0) == -2147483647 - 1);
        static_assert(probe_dweet::to_int(std::numeric_limits <double>::infinity()) == -2147483647 - 1);
        static_assert(probe_dweet::to_int(std::numeric_limits <double>::quiet_NaN()) == -2147483647 - 1);
        static_assert(probe_dweet::to_u8(1e10 + 7) == 0);
        CHECK(probe_dweet::to_int(-1.5) == -1);
        CHECK(probe_dweet::to_int(2147483647.0) == 2147483647);
        CHECK(probe_dweet::to_int(-2147483648.0) == -2147483647 - 1);
        CHECK(probe_dweet::to_int(2147483648.0) == -2147483647 - 1);
        CHECK(probe_dweet::to_int(-2147483649.0) == -2147483647 - 1);
        CHECK(probe_dweet::to_int(std::numeric_limits <double>::infinity()) == -2147483647 - 1);
        CHECK(probe_dweet::to_int(std::numeric_limits <double>::quiet_NaN()) == -2147483647 - 1);
        CHECK(probe_dweet::to_u8(300.7) == 44);
        CHECK(probe_dweet::to_u8(-1.5) == 255);
        CHECK(probe_dweet::to_u8(1e10) == 0);
        CHECK(probe_dweet::to_u8(1e10 + 7) == 0);           // the low byte of -2147483648, not of 1e10 + 7
        CHECK(probe_dweet::R(261.9) == 5);

        probe_dweet dweet;
        CHECK(dweet.arf_value() == doctest::Approx(10.0 / 9.0));
        const std::span <std::uint8_t> screen = dweet.pixels();
        // 1920 wide: a sixth of a pixel a unit; under a pixel both ways, one pixel
        dweet.rect(60, 60, 5, 5, 7);
        CHECK(std::ranges::count(screen, std::uint8_t{7}) == 1);
        CHECK(screen[10 * 320 + 10] == 7);
        // a rectangle at least a pixel each way: from x1 to the pixel before x2, a row each
        dweet.rect(60, 120, 30, 5, 8);
        CHECK(columns_in(screen, 320, 20, 8) == std::vector <int>{10, 11, 12, 13, 14});
        CHECK(std::ranges::count(screen, std::uint8_t{8}) == 5);
        // a negative side is a pixel
        dweet.rect(600, 600, -30, 12, 9);
        CHECK(columns_in(screen, 320, 100, 9) == std::vector <int>{100});
        CHECK(columns_in(screen, 320, 101, 9) == std::vector <int>{100});
        CHECK(std::ranges::count(screen, std::uint8_t{9}) == 2);
        // clipped short of the last column and row, as DrawRectangle_c holds its corners
        dweet.rect(1800, 1100, 600, 600, 10);
        CHECK(columns_in(screen, 320, 183, 10).size() == 19);
        CHECK(columns_in(screen, 320, 183, 10).front() == 300);
        CHECK(screen[183 * 320 + 319] == 0);
        CHECK(screen[199 * 320 + 310] == 0);
        CHECK(screen[198 * 320 + 310] == 10);
        CHECK(std::ranges::count(screen, std::uint8_t{10}) == 19 * 16);
        // off the screen, or at no number, nothing
        dweet.rect(1920, 60, 300, 300, 11);
        dweet.rect(60, 1200, 300, 300, 11);
        dweet.rect(-600, 60, 300, 300, 11);
        dweet.rect(60, 1300, 300, 300, 11);
        dweet.rect(std::numeric_limits <float>::quiet_NaN(), 60, 300, 300, 11);
        dweet.rect(60, std::numeric_limits <float>::infinity(), 300, 300, 11);
        CHECK(std::ranges::count(screen, std::uint8_t{11}) == 0);
        // a side of no number: its far corner's int is -2147483648, so the corners swap and the
        // rectangle runs from the screen's edge to the near corner
        dweet.rect(60, 900, std::numeric_limits <float>::quiet_NaN(), 30, 13);
        CHECK(columns_in(screen, 320, 150, 13) == std::vector <int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
        CHECK(std::ranges::count(screen, std::uint8_t{13}) == 50);
        dweet.rect(900, 60, 30, std::numeric_limits <float>::quiet_NaN(), 14);
        CHECK(columns_in(screen, 320, 0, 14) == std::vector <int>{150, 151, 152, 153, 154});
        CHECK(columns_in(screen, 320, 9, 14) == std::vector <int>{150, 151, 152, 153, 154});
        CHECK(std::ranges::count(screen, std::uint8_t{14}) == 50);
        // a narrower canvas draws larger: 200 wide, 1.6 pixels a unit
        dweet.rect(10, 10, 5, 1, 12, 200);
        CHECK(columns_in(screen, 320, 16, 12) == std::vector <int>{16, 17, 18, 19, 20, 21, 22, 23});
        CHECK(std::ranges::count(screen, std::uint8_t{12}) == 8);

        // a frame clears the screen, then runs the dweet at the frame's time in seconds
        launcher_run run({});
        dweet.draw = [](probe_dweet& d) { d.rect(0, 0, 60, 60, 255); };
        step(dweet, 1.5f / 70.0f);
        step(dweet, 1.0f / 70.0f);
        step(dweet, 1.0f / 70.0f);
        CHECK(dweet.times == std::vector <float>{0.0f, 0.014f, 0.028f});
        CHECK(std::ranges::count(screen, std::uint8_t{255}) == 100);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 200 - 100);
        const std::vector <neutrino::color> px = drawn(run, dweet, {320, 200});
        CHECK(px[0].r == 255);
        CHECK(px[0].g == 255);
        CHECK(px[0].b == 255);
        CHECK(px[320 * 200 - 1].r == 0);
    }
}
