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

#include <bas_program.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>
#include <retrace_task.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// A Bas program whose run() is a test's, its routines opened to the test.
class program final : public demoscene::bas_program {
public:
    using script = std::function <demoscene::retrace_task(program&)>;

    explicit program(script s) : m_script(std::move(s)) {}

    using bas_program::clearkeybuf;
    using bas_program::clearpal;
    using bas_program::cls;
    using bas_program::cyclepal;
    using bas_program::delay;
    using bas_program::displaypic;
    using bas_program::fadedown;
    using bas_program::fademax;
    using bas_program::fadepal;
    using bas_program::fadeup;
    using bas_program::flip;
    using bas_program::getpal;
    using bas_program::keypressed;
    using bas_program::movesprabs;
    using bas_program::putback;
    using bas_program::putsprite;
    using bas_program::random;
    using bas_program::randomize;
    using bas_program::retraces;
    using bas_program::scalepic;
    using bas_program::setpal;
    using bas_program::setrgb;
    using bas_program::setvideo;
    using bas_program::vga_fill;
    using bas_program::screen;
    using bas_program::vretrace;
    using bas_program::waitkey;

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

TEST_SUITE("demoscene::lib::bas_program") {
    using pal_type = demoscene::bas_program::pal_type;

    TEST_CASE("a run goes on from each vretrace at the next frame and starts again when it ends") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.retraces());
            co_await self.vretrace();
            self.marks.push_back(self.retraces());
            co_await self.vretrace();
            co_await self.vretrace();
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
        // second starts at 149/70 s, in second 2: its waitkey(1) goes on at 4 s, frame 280,
        // its own 130th
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.retraces());
            co_await self.waitkey(1);
            self.marks.push_back(self.retraces());
            for (int i = 0; i < 10; ++i) {
                co_await self.vretrace();
            }
        });
        retraces(p, 285);
        CHECK(p.marks == std::vector <std::uint64_t>{0, 140, 0, 130});
    }

    TEST_CASE("the work after retrace j - 1 sees the time of day of retrace j - 1") {
        launcher_run run({});
        // after 70 retraces the time is still in second 0, so waitkey(1) goes on at 140
        program p([](program& self) -> demoscene::retrace_task {
            for (int i = 0; i < 70; ++i) {
                co_await self.vretrace();
            }
            self.marks.push_back(self.retraces());
            co_await self.waitkey(1);
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.vretrace();
            }
        });
        retraces(p, 200);
        CHECK(p.marks == std::vector <std::uint64_t>{70, 140});
    }

    TEST_CASE("each fade takes 64 retraces") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.retraces());
            co_await self.fadeup(pal_type{});
            self.marks.push_back(self.retraces());
            co_await self.fadedown();
            self.marks.push_back(self.retraces());
            co_await self.fademax();
            self.marks.push_back(self.retraces());
            co_await self.fadepal(pal_type{});
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.vretrace();
            }
        });
        retraces(p, 300);
        CHECK(p.marks == std::vector <std::uint64_t>{0, 64, 128, 192, 256});
    }

    TEST_CASE("an exception in a task the run awaits comes out of the frame") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            const auto fail = [](program& owner) -> demoscene::retrace_task {
                co_await owner.vretrace();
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
            co_await self.vretrace();
            throw std::logic_error("the program's own");
        });
        step(p, 1.5f / 70);
        CHECK_THROWS_AS(step(p, 1.0f / 70), std::logic_error);
    }

    TEST_CASE("waitkey(n) goes on as the time of day passes its second by n, or at Enter, emptying the buffer") {
        launcher_run run({});
        // Enter twice before the first waitkey: it goes on at once and empties the buffer, so the
        // next, called in frame 65 (second 0), goes on in frame 70·(0 + 1 + 1) = 140; the next,
        // called in 141 (second 2), in 70·(2 + 2 + 1) = 350
        program p([](program& self) -> demoscene::retrace_task {
            for (int i = 0; i < 64; ++i) {
                co_await self.vretrace();
            }
            co_await self.waitkey(1);
            self.marks.push_back(self.retraces());
            co_await self.vretrace();
            co_await self.waitkey(1);
            self.marks.push_back(self.retraces());
            co_await self.vretrace();
            co_await self.waitkey(2);
            self.marks.push_back(self.retraces());
            co_await self.waitkey(5);
            self.marks.push_back(self.retraces());
            self.marks.push_back(self.keypressed() ? 1 : 0);
            co_await self.waitkey(0);
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.vretrace();
            }
        });
        retraces(p, 600, {10, 11, 400, 500});
        // waitkey(5) from 350 ends at Enter in 400; waitkey(0) waits for a key only, to 500
        CHECK(p.marks == std::vector <std::uint64_t>{64, 140, 350, 400, 0, 500});
    }

    TEST_CASE("Enter waits in the buffer until the program takes it; a run's end empties it") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.keypressed() ? 1 : 0);
            co_await self.vretrace();
            self.marks.push_back(self.keypressed() ? 1 : 0);
            co_await self.vretrace();
        });
        // Enter before frame 1: the run sees it there and ends in frame 2, where the next
        // starts with the buffer empty
        retraces(p, 4, {1});
        CHECK(p.marks == std::vector <std::uint64_t>{0, 1, 0, 0});
    }

    TEST_CASE("a waitkey called as another went on counts from the second that turned") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            co_await self.waitkey(1);           // called in second 0: on in frame 140, at 2 s
            self.marks.push_back(self.retraces());
            co_await self.waitkey(1);           // called at 2 s: on in frame 280
            self.marks.push_back(self.retraces());
            co_await self.waitkey(-2);          // its second already passed: on at once
            self.marks.push_back(self.retraces());
            co_await self.waitkey(1);           // still at 4 s: on in frame 420
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.vretrace();
            }
        });
        retraces(p, 500);
        CHECK(p.marks == std::vector <std::uint64_t>{140, 280, 280, 420});
    }

    TEST_CASE("u_pal's fades are its integer steps, set a retrace after each was worked out") {
        launcher_run run({});
        pal_type to{};
        to[1] = {63, 10, 1};
        to[2] = {0, 63, 0};
        std::vector <pal_type> seen;
        program p([&](program& self) -> demoscene::retrace_task {
            self.clearpal();
            co_await self.fadeup(to);
            co_await self.vretrace();
            co_await self.fademax();
            pal_type mid{};
            mid[1] = {0, 63, 31};
            co_await self.fadepal(mid);
            co_await self.fadedown();
            for (;;) {
                co_await self.vretrace();
            }
        });
        for (int f = 0; f < 4 * 64 + 4; ++f) {
            step(p, (f == 0 ? 1.5f : 1.0f) / 70);
            seen.push_back(p.getpal());
        }
        using entry = demoscene::dac_color;
        CHECK(seen[0][1] == entry{0, 0, 0});           // fadeup's k = 1 not yet set
        CHECK(seen[1][1] == entry{0, 0, 0});           // 63·1 div 64
        CHECK(seen[2][1] == entry{1, 0, 0});           // 63·2 div 64
        CHECK(seen[33][1] == entry{32, 5, 0});         // k = 33
        CHECK(seen[64][1] == entry{63, 10, 1});
        CHECK(seen[64][2] == entry{0, 63, 0});
        CHECK(seen[65][1] == entry{63, 10, 1});        // the vretrace between
        // fademax from frame 66: (63 - c)·k div 64 + c, k = 1 to 64
        CHECK(seen[66][1] == entry{63, 10, 1});
        CHECK(seen[97][1] == entry{63, 36, 32});       // k = 32: 53·32/64 + 10, 62·32/64 + 1
        CHECK(seen[129][1] == entry{63, 63, 63});
        CHECK(seen[129][0] == entry{63, 63, 63});
        // fadepal to mid from frame 130, k = 63 to 0: mid + (63 - mid)·k / 64, truncated
        CHECK(seen[130][1] == entry{62, 63, 62});      // 63·63/64 = 62, 0; 32·63/64 = 31 + 31
        CHECK(seen[130][2] == entry{62, 62, 62});
        CHECK(seen[193][1] == entry{0, 63, 31});
        CHECK(seen[193][2] == entry{0, 0, 0});
        // fadedown from frame 194: c·k div 64, k = 63 to 0
        CHECK(seen[194][1] == entry{0, 62, 30});
        CHECK(seen[257][1] == entry{0, 0, 0});
    }

    TEST_CASE("fadepal truncates a falling step towards zero, as idiv did") {
        launcher_run run({});
        pal_type from{};
        from[5] = {10, 0, 63};
        pal_type to{};
        to[5] = {0, 10, 0};
        std::vector <pal_type> seen;
        program p([&](program& self) -> demoscene::retrace_task {
            self.setpal(from);
            co_await self.fadepal(to);
            for (;;) {
                co_await self.vretrace();
            }
        });
        for (int f = 0; f < 40; ++f) {
            step(p, (f == 0 ? 1.5f : 1.0f) / 70);
            seen.push_back(p.getpal());
        }
        using entry = demoscene::dac_color;
        // k = 63 in frame 1: 10·63/64 = 9; -10·63/64 = -9 (not -10) + 10 = 1; 63·63/64 = 62
        CHECK(seen[1][5] == entry{9, 1, 62});
        // k = 33 in frame 31: 330/64 = 5; -330/64 = -5 + 10 = 5; 2079/64 = 32
        CHECK(seen[31][5] == entry{5, 5, 32});
    }

    TEST_CASE("cyclepal turns its entries round by one, up or down, and setrgb keeps 6 bits") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            for (;;) {
                co_await self.vretrace();
            }
        });
        step(p, 1.5f / 70);
        pal_type pal{};
        for (std::size_t i = 0; i < pal.size(); ++i) {
            pal[i] = {static_cast <std::uint8_t>(i % 64), 0, 0};
        }
        p.setpal(pal);
        p.cyclepal(1, 4, 1);
        using entry = demoscene::dac_color;
        CHECK(p.getpal()[1] == entry{4, 0, 0});
        CHECK(p.getpal()[2] == entry{1, 0, 0});
        CHECK(p.getpal()[4] == entry{3, 0, 0});
        CHECK(p.getpal()[5] == entry{5, 0, 0});
        p.setpal(pal);
        p.cyclepal(0, 255, -1);
        CHECK(p.getpal()[0] == entry{1, 0, 0});
        CHECK(p.getpal()[254] == entry{255 % 64, 0, 0});
        CHECK(p.getpal()[255] == entry{0, 0, 0});
        p.setpal(pal);
        p.cyclepal(0, 255, 0);                         // 0 turns them down, as -1 does
        CHECK(p.getpal()[0] == entry{1, 0, 0});
        CHECK(p.getpal()[255] == entry{0, 0, 0});
        p.setpal(pal);
        p.cyclepal(9, 3, 1);                           // the loop never runs: entry 9 takes 3's
        CHECK(p.getpal()[9] == entry{3, 0, 0});
        CHECK(p.getpal()[8] == entry{8, 0, 0});
        p.setpal(pal);
        p.cyclepal(9, 3, -1);                          // and entry 3 takes 9's
        CHECK(p.getpal()[3] == entry{9, 0, 0});
        CHECK(p.getpal()[4] == entry{4, 0, 0});
        p.setrgb(7, 64 + 5, 128 + 6, 255);
        CHECK(p.getpal()[7] == entry{5, 6, 63});
    }

    TEST_CASE("setvideo clears the screen to the BIOS's DAC; displaypic places a picture, on the screen only") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            for (;;) {
                co_await self.vretrace();
            }
        });
        step(p, 1.5f / 70);
        const std::vector <std::uint8_t> pic{1, 2, 3, 4, 5, 6};
        p.displaypic(318, 198, pic, 2, 2);
        CHECK(p.screen().pixels()[198 * 320 + 318] == 1);
        CHECK(p.screen().pixels()[199 * 320 + 319] == 4);
        CHECK_THROWS_AS(p.displaypic(319, 0, pic, 2, 1), std::out_of_range);
        CHECK_THROWS_AS(p.displaypic(0, 199, pic, 1, 2), std::out_of_range);
        CHECK_THROWS_AS(p.displaypic(-1, 0, pic, 1, 1), std::out_of_range);
        CHECK_THROWS_AS(p.displaypic(0, 0, pic, 4, 2), std::out_of_range);
        CHECK_THROWS_AS(p.displaypic(0, 0, pic, 7, 1), std::out_of_range);  // one pixel short
        p.displaypic(0, 0, pic, 3, 2);
        CHECK(p.screen().pixels()[320 + 2] == 6);
        p.setrgb(1, 1, 2, 3);
        p.setvideo();
        CHECK(std::ranges::count(p.screen().pixels(), std::uint8_t{0}) == 320 * 200);
        const neutrino::palette bios = neutrino::vga_palette();
        for (std::size_t i = 0; i < 256; ++i) {
            const neutrino::color c = bios.get_color(i);
            CAPTURE(i);
            const demoscene::dac_color entry = p.getpal()[i];
            REQUIRE(neutrino::from_vga6(entry.r, entry.g, entry.b) == c);
            REQUIRE(p.screen().get_palette_color(static_cast <int>(i)) == c);
        }
    }

    TEST_CASE("u_pal's step is a + (b - a)·k / 64 a component, truncated towards 0") {
        using demoscene::dac_color;
        using step = demoscene::bas_program;
        static_assert(step::fade_step(dac_color(0, 10, 0), dac_color(10, 0, 63), 63) == dac_color(9, 1, 62));
        static_assert(step::fade_step(dac_color(1, 2, 3), dac_color(40, 50, 60), 0) == dac_color(1, 2, 3));
        static_assert(step::fade_step(dac_color(1, 2, 3), dac_color(40, 50, 60), 64) == dac_color(40, 50, 60));
        step::pal_type from{};
        step::pal_type to{};
        from[3] = dac_color(63, 0, 32);
        to[3] = dac_color(0, 63, 32);
        to[200] = dac_color(63, 63, 63);
        const step::pal_type half = step::fade_step(from, to, 32);
        CHECK(half[3] == dac_color(32, 31, 32));     // 63 + (-63)·32/64: -31.5 truncates to -31; 63·32/64 = 31
        CHECK(half[200] == dac_color(31, 31, 31));
        CHECK(half[0] == dac_color(0, 0, 0));
    }

    TEST_CASE("getpal reads the DAC as the screen holds it, whatever set its entries") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            for (;;) {
                co_await self.vretrace();
            }
        });
        step(p, 1.5f / 70);
        p.screen().set_palette_color(9, neutrino::color(255, 3, 130));
        CHECK(p.getpal()[9] == demoscene::dac_color(63, 0, 32));
        p.screen().set_palette_color(10, demoscene::dac_color(1, 2, 3));
        CHECK(p.getpal()[10] == demoscene::dac_color(1, 2, 3));
    }

    TEST_CASE("cls clears; flip copies over the start of a destination no shorter than its source") {
        std::vector <std::uint8_t> screen{1, 2, 3};
        program::cls(screen);
        CHECK(screen == std::vector <std::uint8_t>{0, 0, 0});
        const std::vector <std::uint8_t> from{1, 2, 3};
        std::vector <std::uint8_t> to{9, 9, 9, 9};
        program::flip(from, to);
        CHECK(to == std::vector <std::uint8_t>{1, 2, 3, 9});
        std::vector <std::uint8_t> shorter(2);
        CHECK_THROWS_AS(program::flip(from, shorter), std::out_of_range);
    }

    TEST_CASE("putsprite draws a sprite but its seethru colour, or-ed in when transparant; putback undoes it") {
        std::vector <std::uint8_t> background(320 * 200, 0x10);
        std::vector <std::uint8_t> screen = background;
        const std::vector <std::uint8_t> picture{1, 0, 2, 3, 4, 0};
        program::sprite_rec sprite;
        sprite.xsize = 3;
        sprite.ysize = 2;
        sprite.buf = picture;
        sprite.seethru = 0;
        program::movesprabs(sprite, 317, 198);
        program::putsprite(sprite, screen);
        const auto at = [&](int x, int y) { return screen[static_cast <std::size_t>(y * 320 + x)]; };
        CHECK(at(317, 198) == 1);
        CHECK(at(318, 198) == 0x10);
        CHECK(at(319, 198) == 2);
        CHECK(at(317, 199) == 3);
        CHECK(at(318, 199) == 4);
        CHECK(at(319, 199) == 0x10);
        CHECK(at(316, 198) == 0x10);
        CHECK(sprite.px == 317);
        CHECK(sprite.py == 198);
        // moved, or-ed in, then put back where it was last drawn
        sprite.transparant = true;
        program::movesprabs(sprite, 0, 0);
        program::putsprite(sprite, screen);
        CHECK(at(0, 0) == 0x11);
        CHECK(at(2, 0) == 0x12);
        CHECK(at(1, 1) == 0x14);
        CHECK(at(2, 1) == 0x10);
        CHECK(at(317, 198) == 1);
        program::movesprabs(sprite, 100, 100);
        program::putback(background, screen, sprite);
        CHECK(at(0, 0) == 0x10);
        CHECK(at(2, 1) == 0x10);
        CHECK(at(317, 198) == 1);
        CHECK(sprite.px == 0);
        // off the screen, or a picture shorter than its size
        for (const auto& [x, y] : {std::pair {318, 0}, std::pair {0, 199}, std::pair {-1, 0}, std::pair {0, -1}}) {
            CAPTURE(x);
            CAPTURE(y);
            program::movesprabs(sprite, x, y);
            CHECK_THROWS_AS(program::putsprite(sprite, screen), std::out_of_range);
        }
        program::movesprabs(sprite, 0, 0);
        std::vector <std::uint8_t> short_screen(320 * 1);
        CHECK_THROWS_AS(program::putsprite(sprite, short_screen), std::out_of_range);
        CHECK_THROWS_AS(program::putback(background, short_screen, sprite), std::out_of_range);
        CHECK_THROWS_AS(program::putback(short_screen, screen, sprite), std::out_of_range);
        sprite.buf = std::span <const std::uint8_t>(picture).first(5);
        CHECK_THROWS_AS(program::putsprite(sprite, screen), std::out_of_range);
    }

    TEST_CASE("vga_fill fills a rectangle of the 320-wide screen, both corners included") {
        std::vector <std::uint8_t> screen(320 * 3);
        program::vga_fill(screen, 318, 1, 319, 2, 7);
        CHECK(lit_pixels(screen, 320) ==
              std::vector <std::array <int, 3>>{{318, 1, 7}, {319, 1, 7}, {318, 2, 7}, {319, 2, 7}});
        CHECK_THROWS_AS(program::vga_fill(screen, 0, 0, 320, 0, 7), std::out_of_range);
        CHECK_THROWS_AS(program::vga_fill(screen, 0, 2, 0, 3, 7), std::out_of_range);
        CHECK_THROWS_AS(program::vga_fill(screen, 1, 0, 0, 0, 7), std::out_of_range);
        CHECK_THROWS_AS(program::vga_fill(screen, -1, 0, 0, 0, 7), std::out_of_range);
    }

    TEST_CASE("scalepic draws a picture by nearest pixels into a rectangle, mirrored by its corners' order") {
        // a 4x2 picture into 2x2: columns 0 and round(1·4/2) = 2, rows 0 and 1
        const std::vector <std::uint8_t> pic{1, 2, 3, 4, 5, 6, 7, 8};
        std::vector <std::uint8_t> screen(64000);
        program::scalepic(pic, 4, 2, 10, 20, 11, 21, screen);
        CHECK(lit_pixels(screen, 320) ==
              std::vector <std::array <int, 3>>{{10, 20, 1}, {11, 20, 3}, {10, 21, 5}, {11, 21, 7}});
        program::cls(screen);
        program::scalepic(pic, 4, 2, 11, 21, 10, 20, screen);
        CHECK(lit_pixels(screen, 320) ==
              std::vector <std::array <int, 3>>{{10, 20, 7}, {11, 20, 5}, {10, 21, 3}, {11, 21, 1}});
    }

    TEST_CASE("scalepic clips a rectangle wider than the screen to 320 columns, rounding halves up") {
        // 4 pixels over 512 columns: column i shows round(i / 128), 64 and 192 the halves
        const std::vector <std::uint8_t> pic{1, 2, 3, 4};
        std::vector <std::uint8_t> screen(64000);
        program::scalepic(pic, 4, 1, 0, 0, 511, 0, screen);
        for (int x = 0; x < 320; ++x) {
            CAPTURE(x);
            CHECK(screen[static_cast <std::size_t>(x)] == (x < 64 ? 1 : x < 192 ? 2 : 3));
        }
        CHECK(std::all_of(screen.begin() + 320, screen.end(), [](std::uint8_t c) { return c == 0; }));
    }

    TEST_CASE("scalepic throws for a rectangle off the screen and for a picture shorter than it reads") {
        const std::vector <std::uint8_t> pic{1, 2, 3, 4};
        std::vector <std::uint8_t> screen(64000);
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 0, -1, 0, 0, screen), std::out_of_range);
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 318, 0, 321, 0, screen), std::out_of_range);
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 318, 0, 320, 0, screen), std::out_of_range);
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 0, 198, 0, 200, screen), std::out_of_range);
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 0, 0, 1, 1, std::span <std::uint8_t>(screen).first(63999)),
                        std::out_of_range);
        // row 3 of four shows the picture's row round(3·2/4) = 2, which a 2x2 picture has not
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 0, 0, 3, 3, screen), std::out_of_range);
        CHECK_THROWS_AS(program::scalepic(pic, 0, 2, 0, 0, 3, 3, screen), std::out_of_range);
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
                co_await self.vretrace();
            }
            self.randomize();
            self.numbers.push_back(self.random(100));
            self.numbers.push_back(self.random(320));
            for (;;) {
                co_await self.vretrace();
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
            co_await self.vretrace();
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
            co_await self.vretrace();           // the frame's end, and the time kept gone
            co_await self.delay(50);            // 3.5: three, then the wait to the fourth
            self.marks.push_back(self.retraces());
            co_await self.vretrace();
            self.marks.push_back(self.retraces());
            co_await self.delay(10);            // 0.7, the rest gone with the retrace
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.vretrace();
            }
        });
        retraces(p, 30);
        CHECK(p.marks == std::vector <std::uint64_t>{7, 7, 8, 8, 8, 12, 13, 13});
    }
}
