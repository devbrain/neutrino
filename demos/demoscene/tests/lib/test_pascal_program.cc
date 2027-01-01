//
// Bas van Gaalen's units as his programs run on them: runs from retrace to retrace, the time of
// day, keys, fades and palettes, the screen, sprites, scaled pictures, and Turbo Pascal's random
// numbers and delay.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include <runtime/pascal_program.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>
#include <runtime/retrace_task.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// A Bas program whose run() is a test's, its routines opened to the test.
class program final : public demoscene::pascal_program {
public:
    using script = std::function <demoscene::retrace_task(program&)>;

    explicit program(script s) : m_script(std::move(s)) {}

    using pascal_program::clear;
    using pascal_program::clear_keys;
    using pascal_program::clear_palette;
    using pascal_program::cycle_palette;
    using pascal_program::delay;
    using pascal_program::draw_image;
    using pascal_program::draw_image_scaled;
    using pascal_program::draw_rect_fill;
    using pascal_program::draw_sprite;
    using pascal_program::erase_sprite;
    using pascal_program::fade_in;
    using pascal_program::fade_out;
    using pascal_program::fade_to;
    using pascal_program::fade_to_white;
    using pascal_program::flip;
    using pascal_program::get_palette;
    using pascal_program::key_pressed;
    using pascal_program::random;
    using pascal_program::randomize;
    using pascal_program::retraces;
    using pascal_program::screen;
    using pascal_program::set_mode_13h;
    using pascal_program::set_palette;
    using pascal_program::wait_key;
    using pascal_program::wait_retrace;

    std::vector <std::uint64_t> marks;      // retraces() where the script marked them
    std::vector <int> numbers;              // what the script drew from random()
    int runs = 0;

private:
    demoscene::retrace_task run() override {
        ++runs;
        return m_script(*this);
    }

    script m_script;
};

/// Runs @p p for @p frames retraces, a frame each, pressing Enter before those in @p enter.
void retraces(program& p, int frames, std::vector <int> enter = {}) {
    for (int f = 0; f < frames; ++f) {
        const bool press = std::ranges::find(enter, f) != enter.end();
        step_frame(p, 70, f, press ? std::optional <neutrino::key>(neutrino::key::return_key) : std::nullopt);
    }
}

} // namespace

TEST_SUITE("demoscene::lib::pascal_program") {
    using palette = demoscene::pascal_program::palette;

    TEST_CASE("a run goes on from each wait_retrace at the next frame and starts again when it ends") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.retraces());
            co_await self.wait_retrace();
            self.marks.push_back(self.retraces());
            co_await self.wait_retrace();
            co_await self.wait_retrace();
            self.marks.push_back(self.retraces());
        });
        retraces(p, 5);
        // run 1: frames 0, 1 and 3, where it ends; run 2 starts in frame 3 and waits in 4
        CHECK(p.marks == std::vector <std::uint64_t>{0, 1, 3, 0, 1});
        CHECK(p.runs == 2);
    }

    TEST_CASE("the time of day goes on from one run to the next") {
        launcher_run run({});
        // the first run waits from second 0 to frame 140 and ends in frame 150, where the
        // second starts at 149/70 s, in second 2: its wait_key(1) goes on at 4 s, frame 280,
        // its own 130th
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.retraces());
            co_await self.wait_key(1);
            self.marks.push_back(self.retraces());
            for (int i = 0; i < 10; ++i) {
                co_await self.wait_retrace();
            }
        });
        retraces(p, 285);
        CHECK(p.marks == std::vector <std::uint64_t>{0, 140, 0, 130});
    }

    TEST_CASE("the work after retrace j - 1 sees the time of day of retrace j - 1") {
        launcher_run run({});
        // after 70 retraces the time is still in second 0, so wait_key(1) goes on at 140
        program p([](program& self) -> demoscene::retrace_task {
            for (int i = 0; i < 70; ++i) {
                co_await self.wait_retrace();
            }
            self.marks.push_back(self.retraces());
            co_await self.wait_key(1);
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.wait_retrace();
            }
        });
        retraces(p, 200);
        CHECK(p.marks == std::vector <std::uint64_t>{70, 140});
    }

    TEST_CASE("each fade takes 64 retraces") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.retraces());
            co_await self.fade_in(palette{});
            self.marks.push_back(self.retraces());
            co_await self.fade_out();
            self.marks.push_back(self.retraces());
            co_await self.fade_to_white();
            self.marks.push_back(self.retraces());
            co_await self.fade_to(palette{});
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.wait_retrace();
            }
        });
        retraces(p, 300);
        CHECK(p.marks == std::vector <std::uint64_t>{0, 64, 128, 192, 256});
    }

    TEST_CASE("an exception in a task the run awaits comes out of the frame") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            const auto fail = [](program& owner) -> demoscene::retrace_task {
                co_await owner.wait_retrace();
                throw std::logic_error("the routine's own");
            };
            co_await fail(self);
            self.marks.push_back(1);
        });
        step(p, 1.5f / 70);
        CHECK_THROWS_AS(step(p, 1.0f / 70), std::logic_error);
        CHECK(p.marks.empty());
    }

    TEST_CASE("what a run throws comes out of the frame") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            co_await self.wait_retrace();
            throw std::logic_error("the program's own");
        });
        step(p, 1.5f / 70);
        CHECK_THROWS_AS(step(p, 1.0f / 70), std::logic_error);
    }

    TEST_CASE("wait_key(n) goes on as the time of day passes its second by n, or at Enter, emptying the buffer") {
        launcher_run run({});
        // Enter twice before the first wait_key: it goes on at once and empties the buffer, so the
        // next, called in frame 65 (second 0), goes on in frame 70·(0 + 1 + 1) = 140; the next,
        // called in 141 (second 2), in 70·(2 + 2 + 1) = 350
        program p([](program& self) -> demoscene::retrace_task {
            for (int i = 0; i < 64; ++i) {
                co_await self.wait_retrace();
            }
            co_await self.wait_key(1);
            self.marks.push_back(self.retraces());
            co_await self.wait_retrace();
            co_await self.wait_key(1);
            self.marks.push_back(self.retraces());
            co_await self.wait_retrace();
            co_await self.wait_key(2);
            self.marks.push_back(self.retraces());
            co_await self.wait_key(5);
            self.marks.push_back(self.retraces());
            self.marks.push_back(self.key_pressed() ? 1 : 0);
            co_await self.wait_key(0);
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.wait_retrace();
            }
        });
        retraces(p, 600, {10, 11, 400, 500});
        // wait_key(5) from 350 ends at Enter in 400; wait_key(0) waits for a key only, to 500
        CHECK(p.marks == std::vector <std::uint64_t>{64, 140, 350, 400, 0, 500});
    }

    TEST_CASE("Enter waits in the buffer until the program takes it; a run's end empties it") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.key_pressed() ? 1 : 0);
            co_await self.wait_retrace();
            self.marks.push_back(self.key_pressed() ? 1 : 0);
            co_await self.wait_retrace();
        });
        // Enter before frame 1: the run sees it there and ends in frame 2, where the next
        // starts with the buffer empty
        retraces(p, 4, {1});
        CHECK(p.marks == std::vector <std::uint64_t>{0, 1, 0, 0});
    }

    TEST_CASE("a wait_key called as another went on counts from the second that turned") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            co_await self.wait_key(1);           // called in second 0: on in frame 140, at 2 s
            self.marks.push_back(self.retraces());
            co_await self.wait_key(1);           // called at 2 s: on in frame 280
            self.marks.push_back(self.retraces());
            co_await self.wait_key(-2);          // its second already passed: on at once
            self.marks.push_back(self.retraces());
            co_await self.wait_key(1);           // still at 4 s: on in frame 420
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.wait_retrace();
            }
        });
        retraces(p, 500);
        CHECK(p.marks == std::vector <std::uint64_t>{140, 280, 280, 420});
    }

    TEST_CASE("u_pal's fades are its integer steps, set a retrace after each was worked out") {
        launcher_run run({});
        palette to{};
        to[1] = {63, 10, 1};
        to[2] = {0, 63, 0};
        std::vector <palette> seen;
        program p([&](program& self) -> demoscene::retrace_task {
            self.clear_palette();
            co_await self.fade_in(to);
            co_await self.wait_retrace();
            co_await self.fade_to_white();
            palette mid{};
            mid[1] = {0, 63, 31};
            co_await self.fade_to(mid);
            co_await self.fade_out();
            for (;;) {
                co_await self.wait_retrace();
            }
        });
        for (int f = 0; f < 4 * 64 + 4; ++f) {
            step(p, (f == 0 ? 1.5f : 1.0f) / 70);
            seen.push_back(p.get_palette());
        }
        using entry = demoscene::dac_color;
        CHECK(seen[0][1] == entry{0, 0, 0});           // fade_in's k = 1 not yet set
        CHECK(seen[1][1] == entry{0, 0, 0});           // 63·1 div 64
        CHECK(seen[2][1] == entry{1, 0, 0});           // 63·2 div 64
        CHECK(seen[33][1] == entry{32, 5, 0});         // k = 33
        CHECK(seen[64][1] == entry{63, 10, 1});
        CHECK(seen[64][2] == entry{0, 63, 0});
        CHECK(seen[65][1] == entry{63, 10, 1});        // the wait_retrace between
        // fade_to_white from frame 66: (63 - c)·k div 64 + c, k = 1 to 64
        CHECK(seen[66][1] == entry{63, 10, 1});
        CHECK(seen[97][1] == entry{63, 36, 32});       // k = 32: 53·32/64 + 10, 62·32/64 + 1
        CHECK(seen[129][1] == entry{63, 63, 63});
        CHECK(seen[129][0] == entry{63, 63, 63});
        // fade_to to mid from frame 130, k = 63 to 0: mid + (63 - mid)·k / 64, truncated
        CHECK(seen[130][1] == entry{62, 63, 62});      // 63·63/64 = 62, 0; 32·63/64 = 31 + 31
        CHECK(seen[130][2] == entry{62, 62, 62});
        CHECK(seen[193][1] == entry{0, 63, 31});
        CHECK(seen[193][2] == entry{0, 0, 0});
        // fade_out from frame 194: c·k div 64, k = 63 to 0
        CHECK(seen[194][1] == entry{0, 62, 30});
        CHECK(seen[257][1] == entry{0, 0, 0});
    }

    TEST_CASE("fade_to truncates a falling step towards zero, as idiv did") {
        launcher_run run({});
        palette from{};
        from[5] = {10, 0, 63};
        palette to{};
        to[5] = {0, 10, 0};
        std::vector <palette> seen;
        program p([&](program& self) -> demoscene::retrace_task {
            self.set_palette(from);
            co_await self.fade_to(to);
            for (;;) {
                co_await self.wait_retrace();
            }
        });
        for (int f = 0; f < 40; ++f) {
            step(p, (f == 0 ? 1.5f : 1.0f) / 70);
            seen.push_back(p.get_palette());
        }
        using entry = demoscene::dac_color;
        // k = 63 in frame 1: 10·63/64 = 9; -10·63/64 = -9 (not -10) + 10 = 1; 63·63/64 = 62
        CHECK(seen[1][5] == entry{9, 1, 62});
        // k = 33 in frame 31: 330/64 = 5; -330/64 = -5 + 10 = 5; 2079/64 = 32
        CHECK(seen[31][5] == entry{5, 5, 32});
    }

    TEST_CASE("cycle_palette turns its entries round by one, up or down") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            for (;;) {
                co_await self.wait_retrace();
            }
        });
        step(p, 1.5f / 70);
        palette pal{};
        for (std::size_t i = 0; i < pal.size(); ++i) {
            pal[i] = {static_cast <std::uint8_t>(i % 64), 0, 0};
        }
        p.set_palette(pal);
        p.cycle_palette(1, 4, 1);
        using entry = demoscene::dac_color;
        CHECK(p.get_palette()[1] == entry{4, 0, 0});
        CHECK(p.get_palette()[2] == entry{1, 0, 0});
        CHECK(p.get_palette()[4] == entry{3, 0, 0});
        CHECK(p.get_palette()[5] == entry{5, 0, 0});
        p.set_palette(pal);
        p.cycle_palette(0, 255, -1);
        CHECK(p.get_palette()[0] == entry{1, 0, 0});
        CHECK(p.get_palette()[254] == entry{255 % 64, 0, 0});
        CHECK(p.get_palette()[255] == entry{0, 0, 0});
        p.set_palette(pal);
        p.cycle_palette(0, 255, 0);                         // 0 turns them down, as -1 does
        CHECK(p.get_palette()[0] == entry{1, 0, 0});
        CHECK(p.get_palette()[255] == entry{0, 0, 0});
        p.set_palette(pal);
        p.cycle_palette(9, 3, 1);                           // the loop never runs: entry 9 takes 3's
        CHECK(p.get_palette()[9] == entry{3, 0, 0});
        CHECK(p.get_palette()[8] == entry{8, 0, 0});
        p.set_palette(pal);
        p.cycle_palette(9, 3, -1);                          // and entry 3 takes 9's
        CHECK(p.get_palette()[3] == entry{9, 0, 0});
        CHECK(p.get_palette()[4] == entry{4, 0, 0});
    }

    TEST_CASE("set_mode_13h clears the screen to the BIOS's DAC and CRTC; draw_image places a picture, on the screen "
              "only") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            for (;;) {
                co_await self.wait_retrace();
            }
        });
        step(p, 1.5f / 70);
        const std::vector <std::uint8_t> pic{1, 2, 3, 4, 5, 6};
        p.draw_image(318, 198, {2, 2, pic});
        CHECK(p.screen().pixels()[198 * 320 + 318] == 1);
        CHECK(p.screen().pixels()[199 * 320 + 319] == 4);
        CHECK_THROWS_AS(p.draw_image(319, 0, {2, 1, pic}), std::out_of_range);
        CHECK_THROWS_AS(p.draw_image(0, 199, {1, 2, pic}), std::out_of_range);
        CHECK_THROWS_AS(p.draw_image(-1, 0, {1, 1, pic}), std::out_of_range);
        CHECK_THROWS_AS(p.draw_image(0, 0, {4, 2, pic}), std::out_of_range);
        CHECK_THROWS_AS(p.draw_image(0, 0, {7, 1, pic}), std::out_of_range);  // one pixel short
        p.draw_image(0, 0, {3, 2, pic});
        CHECK(p.screen().pixels()[320 + 2] == 6);
        p.screen().set_palette_color(1, demoscene::dac_color(1, 2, 3));
        p.set_mode_13h();
        CHECK(std::ranges::count(p.screen().pixels(), std::uint8_t{0}) == 320 * 200);
        const neutrino::palette bios = neutrino::vga_palette();
        for (std::size_t i = 0; i < 256; ++i) {
            const neutrino::color c = bios.get_color(i);
            CAPTURE(i);
            const demoscene::dac_color entry = p.get_palette()[i];
            REQUIRE(neutrino::from_vga6(entry.r, entry.g, entry.b) == c);
            REQUIRE(p.screen().get_palette_color(static_cast <int>(i)) == c);
        }
        // the start address, the split and the offset as the BIOS sets them: memory's rows shown
        // one after another from its first
        p.screen().set_start_address(320);
        p.screen().set_line_compare(99);
        p.screen().set_offset(0);
        p.set_mode_13h();
        for (int y = 0; y < 200; ++y) {
            std::ranges::fill(p.screen().row(y), static_cast <std::uint8_t>(1 + y % 15));
        }
        const std::vector <neutrino::color> px = screen_shot(run, p.screen(), {320, 200});
        for (std::size_t y = 0; y < 200; ++y) {
            CAPTURE(y);
            REQUIRE(px[y * 320 + 5] == bios.get_color(1 + y % 15));
        }
    }

    TEST_CASE("u_pal's step is a + (b - a)·k / 64 a component, truncated towards 0") {
        using demoscene::dac_color;
        using step = demoscene::pascal_program;
        static_assert(step::fade_step(dac_color(0, 10, 0), dac_color(10, 0, 63), 63) == dac_color(9, 1, 62));
        static_assert(step::fade_step(dac_color(1, 2, 3), dac_color(40, 50, 60), 0) == dac_color(1, 2, 3));
        static_assert(step::fade_step(dac_color(1, 2, 3), dac_color(40, 50, 60), 64) == dac_color(40, 50, 60));
        step::palette from{};
        step::palette to{};
        from[3] = dac_color(63, 0, 32);
        to[3] = dac_color(0, 63, 32);
        to[200] = dac_color(63, 63, 63);
        const step::palette half = step::fade_step(from, to, 32);
        CHECK(half[3] == dac_color(32, 31, 32));     // 63 + (-63)·32/64: -31.5 truncates to -31; 63·32/64 = 31
        CHECK(half[200] == dac_color(31, 31, 31));
        CHECK(half[0] == dac_color(0, 0, 0));
    }

    TEST_CASE("get_palette reads the DAC as the screen holds it, whatever set its entries") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            for (;;) {
                co_await self.wait_retrace();
            }
        });
        step(p, 1.5f / 70);
        p.screen().set_palette_color(9, neutrino::color(255, 3, 130));
        CHECK(p.get_palette()[9] == demoscene::dac_color(63, 0, 32));
        p.screen().set_palette_color(10, demoscene::dac_color(1, 2, 3));
        CHECK(p.get_palette()[10] == demoscene::dac_color(1, 2, 3));
    }

    TEST_CASE("clear clears; flip copies over the start of a destination no shorter than its source") {
        std::vector <std::uint8_t> screen{1, 2, 3};
        program::clear(screen);
        CHECK(screen == std::vector <std::uint8_t>{0, 0, 0});
        const std::vector <std::uint8_t> from{1, 2, 3};
        std::vector <std::uint8_t> to{9, 9, 9, 9};
        program::flip(from, to);
        CHECK(to == std::vector <std::uint8_t>{1, 2, 3, 9});
        std::vector <std::uint8_t> shorter(2);
        CHECK_THROWS_AS(program::flip(from, shorter), std::out_of_range);
    }

    TEST_CASE("draw_sprite draws a sprite but its colour key, or-ed in for or_into; erase_sprite undoes it") {
        std::vector <std::uint8_t> background(320 * 200, 0x10);
        std::vector <std::uint8_t> screen = background;
        const std::vector <std::uint8_t> picture{1, 0, 2, 3, 4, 0};
        program::sprite s;
        s.width = 3;
        s.height = 2;
        s.pixels = picture;
        s.color_key = 0;
        s.move_to(317, 198);
        CHECK(s.x == 317);
        CHECK(s.y == 198);
        program::draw_sprite(s, screen);
        const auto at = [&](int x, int y) { return screen[static_cast <std::size_t>(y * 320 + x)]; };
        CHECK(at(317, 198) == 1);
        CHECK(at(318, 198) == 0x10);
        CHECK(at(319, 198) == 2);
        CHECK(at(317, 199) == 3);
        CHECK(at(318, 199) == 4);
        CHECK(at(319, 199) == 0x10);
        CHECK(at(316, 198) == 0x10);
        CHECK(s.last_x == 317);
        CHECK(s.last_y == 198);
        // moved, or-ed in, then put back where it was last drawn
        s.or_into = true;
        s.move_to(0, 0);
        program::draw_sprite(s, screen);
        CHECK(at(0, 0) == 0x11);
        CHECK(at(2, 0) == 0x12);
        CHECK(at(1, 1) == 0x14);
        CHECK(at(2, 1) == 0x10);
        CHECK(at(317, 198) == 1);
        s.move_to(100, 100);
        program::erase_sprite(background, screen, s);
        CHECK(at(0, 0) == 0x10);
        CHECK(at(2, 0) == 0x10);
        CHECK(at(1, 1) == 0x10);
        CHECK(at(2, 1) == 0x10);
        CHECK(at(317, 198) == 1);
        CHECK(s.last_x == 0);
        // off the screen, or a picture shorter than its size
        for (const auto& [x, y] : {std::pair {318, 0}, std::pair {0, 199}, std::pair {-1, 0}, std::pair {0, -1}}) {
            CAPTURE(x);
            CAPTURE(y);
            s.move_to(x, y);
            CHECK_THROWS_AS(program::draw_sprite(s, screen), std::out_of_range);
        }
        s.move_to(0, 0);
        std::vector <std::uint8_t> short_screen(320 * 1);
        CHECK_THROWS_AS(program::draw_sprite(s, short_screen), std::out_of_range);
        CHECK_THROWS_AS(program::erase_sprite(background, short_screen, s), std::out_of_range);
        CHECK_THROWS_AS(program::erase_sprite(short_screen, screen, s), std::out_of_range);
        s.pixels = std::span <const std::uint8_t>(picture).first(5);
        CHECK_THROWS_AS(program::draw_sprite(s, screen), std::out_of_range);
        // a key that is no colour; no key draws every pixel, and or-ed in, its 0s change nothing
        s.pixels = picture;
        for (const int key : {-2, 256}) {
            CAPTURE(key);
            s.color_key = key;
            CHECK_THROWS_AS(program::draw_sprite(s, screen), std::invalid_argument);
        }
        s.color_key = -1;
        s.or_into = false;
        s.move_to(10, 10);
        program::draw_sprite(s, screen);
        CHECK(at(11, 10) == 0);
        CHECK(at(12, 11) == 0);
        s.or_into = true;
        s.move_to(20, 10);
        program::draw_sprite(s, screen);
        CHECK(at(20, 10) == 0x11);
        CHECK(at(21, 10) == 0x10);
        CHECK(at(22, 11) == 0x10);
        const std::vector <std::uint8_t> bright{255, 0x0f};
        s.pixels = bright;
        s.width = 2;
        s.height = 1;
        s.move_to(30, 10);
        program::draw_sprite(s, screen);         // no key: 255 or-ed in too
        CHECK(at(30, 10) == 255);
        CHECK(at(31, 10) == 0x1f);
    }

    TEST_CASE("draw_rect_fill fills a rectangle of the 320-wide screen, both corners included") {
        std::vector <std::uint8_t> screen(320 * 3);
        program::draw_rect_fill(screen, 318, 1, 319, 2, 7);
        CHECK(lit_pixels(screen, 320) ==
              std::vector <std::array <int, 3>>{{318, 1, 7}, {319, 1, 7}, {318, 2, 7}, {319, 2, 7}});
        CHECK_THROWS_AS(program::draw_rect_fill(screen, 0, 0, 320, 0, 7), std::out_of_range);
        CHECK_THROWS_AS(program::draw_rect_fill(screen, 0, 2, 0, 3, 7), std::out_of_range);
        CHECK_THROWS_AS(program::draw_rect_fill(screen, 1, 0, 0, 0, 7), std::out_of_range);
        CHECK_THROWS_AS(program::draw_rect_fill(screen, -1, 0, 0, 0, 7), std::out_of_range);
    }

    TEST_CASE("draw_image_scaled draws a picture by nearest pixels into a rectangle, mirrored by its corners' order") {
        // a 4x2 picture into 2x2: columns 0 and round(1·4/2) = 2, rows 0 and 1
        const std::vector <std::uint8_t> pic{1, 2, 3, 4, 5, 6, 7, 8};
        std::vector <std::uint8_t> screen(64000);
        program::draw_image_scaled({4, 2, pic}, 10, 20, 11, 21, screen);
        CHECK(lit_pixels(screen, 320) ==
              std::vector <std::array <int, 3>>{{10, 20, 1}, {11, 20, 3}, {10, 21, 5}, {11, 21, 7}});
        program::clear(screen);
        program::draw_image_scaled({4, 2, pic}, 11, 21, 10, 20, screen);
        CHECK(lit_pixels(screen, 320) ==
              std::vector <std::array <int, 3>>{{10, 20, 7}, {11, 20, 5}, {10, 21, 3}, {11, 21, 1}});
    }

    TEST_CASE("draw_image_scaled clips a rectangle wider than the screen to 320 columns, rounding halves up") {
        // 4 pixels over 512 columns: column i shows round(i / 128), 64 and 192 the halves
        const std::vector <std::uint8_t> pic{1, 2, 3, 4};
        std::vector <std::uint8_t> screen(64000);
        program::draw_image_scaled({4, 1, pic}, 0, 0, 511, 0, screen);
        for (int x = 0; x < 320; ++x) {
            CAPTURE(x);
            CHECK(screen[static_cast <std::size_t>(x)] == (x < 64 ? 1 : x < 192 ? 2 : 3));
        }
        CHECK(std::all_of(screen.begin() + 320, screen.end(), [](std::uint8_t c) { return c == 0; }));
    }

    TEST_CASE("draw_image_scaled throws for a rectangle off the screen and for a picture shorter than it reads") {
        const std::vector <std::uint8_t> pic{1, 2, 3, 4};
        std::vector <std::uint8_t> screen(64000);
        CHECK_THROWS_AS(program::draw_image_scaled({2, 2, pic}, 0, -1, 0, 0, screen), std::out_of_range);
        CHECK_THROWS_AS(program::draw_image_scaled({2, 2, pic}, 318, 0, 321, 0, screen), std::out_of_range);
        CHECK_THROWS_AS(program::draw_image_scaled({2, 2, pic}, 318, 0, 320, 0, screen), std::out_of_range);
        CHECK_THROWS_AS(program::draw_image_scaled({2, 2, pic}, 0, 198, 0, 200, screen), std::out_of_range);
        const auto short_screen = std::span <std::uint8_t>(screen).first(63999);
        CHECK_THROWS_AS(program::draw_image_scaled({2, 2, pic}, 0, 0, 1, 1, short_screen), std::out_of_range);
        // row 3 of four shows the picture's row round(3·2/4) = 2, which a 2x2 picture has not
        CHECK_THROWS_AS(program::draw_image_scaled({2, 2, pic}, 0, 0, 3, 3, screen), std::out_of_range);
        CHECK_THROWS_AS(program::draw_image_scaled({0, 2, pic}, 0, 0, 3, 3, screen), std::out_of_range);
    }

    TEST_CASE("random draws Turbo Pascal's numbers, from a seed of 0 until randomize sets it from the time") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.numbers.push_back(self.random(100));
            self.numbers.push_back(self.random(100));
            self.numbers.push_back(self.random(0));
            // 12:00:00.00: the seed is 0x00000c00
            self.randomize();
            self.numbers.push_back(self.random(100));
            // 105 retraces on, 12:00:01.50: the seed is 0x01320c00
            for (int i = 0; i < 106; ++i) {
                co_await self.wait_retrace();
            }
            self.randomize();
            self.numbers.push_back(self.random(100));
            self.numbers.push_back(self.random(320));
            for (;;) {
                co_await self.wait_retrace();
            }
        });
        retraces(p, 110);
        CHECK(p.numbers == std::vector <int>{0, 3, 0, 39, 20, 224});
    }

    TEST_CASE("a run starts again from a seed of 0") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.numbers.push_back(self.random(100));
            self.randomize();
            co_await self.wait_retrace();
        });
        retraces(p, 2);
        CHECK(p.numbers == std::vector <int>{0, 0});
    }

    TEST_CASE("delay waits for the retraces its milliseconds reach, the rest of a frame kept for the next") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            co_await self.delay(100);           // 7 retraces
            self.marks.push_back(self.retraces());
            co_await self.delay(7);             // 0.49 of one: none
            self.marks.push_back(self.retraces());
            co_await self.delay(8);             // 0.56 more: the retrace, 0.05 of the next
            self.marks.push_back(self.retraces());
            co_await self.delay(-5);
            self.marks.push_back(self.retraces());
            co_await self.delay(13);            // 0.91 more: none
            self.marks.push_back(self.retraces());
            co_await self.wait_retrace();       // the frame's end, and the time kept gone
            co_await self.delay(50);            // 3.5: three, then the wait to the fourth
            self.marks.push_back(self.retraces());
            co_await self.wait_retrace();
            self.marks.push_back(self.retraces());
            co_await self.delay(10);            // 0.7, the rest gone with the retrace
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.wait_retrace();
            }
        });
        retraces(p, 30);
        CHECK(p.marks == std::vector <std::uint64_t>{7, 7, 8, 8, 8, 12, 13, 13});
    }
}
