//
// The mode 13h programs' base: the DAC's 6 bits, and the maximum scan line.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

#include <mode13h_program.hh>
#include <neutrino/video/color.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// A program that sets DAC entry 128 from bytes past 6 bits and fills its screen with the entry.
class dac_probe final : public demoscene::mode13h_program {
public:
    dac_probe() { set_dac(128, 64, 75, 127); }

private:
    void frame() override { std::ranges::fill(virtual_screen(), std::uint8_t{128}); }
};

} // namespace

TEST_SUITE("demoscene::lib::mode13h_program") {
    TEST_CASE("the DAC keeps the low 6 bits of each byte a program writes to it") {
        launcher_run run({});
        dac_probe probe;
        step(probe, 1.5f / 70.0f);
        const std::vector <neutrino::color> shot = drawn(run, probe, {320, 200});
        CHECK(std::ranges::count(shot, neutrino::color(0, 44, 255)) == 64000);   // 0, 11 and 63 of 63
    }

    TEST_CASE("the maximum scan line shows each row of the virtual screen on that many scanlines plus one") {
        launcher_run run({});
        // rows red and white by turns
        class probe final : public demoscene::mode13h_program {
        public:
            explicit probe(int value) {
                set_dac(1, 63, 63, 63);
                set_dac(2, 63, 0, 0);
                set_max_scan_line(value);
            }

        private:
            void frame() override {
                const std::span <std::uint8_t> screen = virtual_screen();
                for (std::size_t i = 0; i < screen.size(); ++i) {
                    screen[i] = (i / 320) % 2 == 0 ? 2 : 1;
                }
            }
        };
        for (const int value : {1, 3, 7}) {
            CAPTURE(value);
            probe p(value);
            step(p, 1.0f / 70.0f, std::nullopt);
            const std::vector <neutrino::color> px = drawn(run, p, {320, 200});
            for (int y = 0; y < 200; ++y) {
                CAPTURE(y);
                // canvas row y: scanlines 2y and 2y + 1
                const bool red = (2 * y / (value + 1)) % 2 == 0;
                CHECK(px[static_cast <std::size_t>(y * 320 + 5)].g == (red ? 0 : 255));
            }
        }
        for (const int value : {-1, 0, 2, 32, 33}) {
            CAPTURE(value);
            CHECK_THROWS_AS((void) probe{value}, std::invalid_argument);
        }
    }
}
