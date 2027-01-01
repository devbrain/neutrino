//
// The ports' base: the display's frames a second, the program's keys before its frames, the
// screen cleared or kept at each frame's start, the frame's time and the families' clocks made
// from it, the screen made again, and on a text screen the vertical retrace each frame is.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>
#include <screen/frame_time.hh>
#include <screen/screen_effect.hh>
#include <text/text_mode_canvas.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

using demoscene::frame_start;
using demoscene::frame_time;

/// A program on a screen that tells what its base does with it: it logs its keys and frames,
/// keeps each frame's time, and lights the screen's first and last pixels in entry 7, noting
/// whether each frame found them cleared.
class probe final : public demoscene::screen_effect {
public:
    explicit probe(const demoscene::display& d, frame_start start = frame_start::keep)
        : demoscene::screen_effect(d, start) {}

    using demoscene::screen_effect::new_screen;
    using demoscene::screen_effect::screen;
    using demoscene::screen_effect::time;

    std::vector <std::string> log;
    std::vector <frame_time> times;
    bool found_cleared = true;

    [[nodiscard]] std::ptrdiff_t frames() const { return std::count(log.begin(), log.end(), "frame"); }

private:
    void keys(const neutrino::input_snapshot& in) override {
        log.emplace_back(in.pressed(neutrino::key::c) ? "keys c" : "keys");
    }
    void frame() override {
        log.emplace_back("frame");
        times.push_back(time());
        const auto pixels = screen().pixels();
        found_cleared = found_cleared && pixels.front() == 0 && pixels.back() == 0;
        pixels.front() = 7;
        pixels.back() = 7;
    }
};

/// A program on a text screen that counts its frames, and notes whether each found cell 1 blank.
class text_probe final : public demoscene::text_screen_effect {
public:
    explicit text_probe(frame_start start = frame_start::keep)
        : demoscene::text_screen_effect(demoscene::text_mode::vga_80x25, start) {}

    using demoscene::text_screen_effect::new_screen;
    using demoscene::text_screen_effect::screen;
    using demoscene::text_screen_effect::time;

    int frames = 0;
    bool found_cleared = true;

private:
    void frame() override {
        ++frames;
        found_cleared = found_cleared && screen().cell(1, 0) == demoscene::text_cell{};
        screen().cell(1, 0).character = 'A';
    }
};

} // namespace

TEST_SUITE("demoscene::lib::screen_effect") {
    TEST_CASE("frames come at the display's rate; the fraction of one waits; a long update catches up 8 at most") {
        launcher_run run({});                   // the screen needs the application
        probe vga(demoscene::mode_13h);         // 70 a second
        step(vga, 0.1f);                        // 7 exactly
        CHECK(vga.frames() == 7);
        step(vga, 0.05f);                       // 3.5: 3, and half a frame owed
        CHECK(vga.frames() == 10);
        step(vga, 0.05f);                       // 4
        CHECK(vga.frames() == 14);
        step(vga, 1.0f);                        // 70 owed: 8
        CHECK(vga.frames() == 22);
        step(vga, 0.0f);                        // the rest is not owed later
        CHECK(vga.frames() == 22);
        for (const demoscene::display* d : {&demoscene::window_320x240, &demoscene::vga_640x480,
                                            &demoscene::window_320x200}) {
            probe sixty(*d);                    // 60 a second
            step(sixty, 0.1f);
            CHECK(sixty.frames() == 6);
        }
        probe x86(demoscene::mode_13h_framework);
        step(x86, 0.1f);
        CHECK(x86.frames() == 7);
        text_probe text;
        step(text, 0.1f);
        CHECK(text.frames == 7);
    }

    TEST_CASE("the program's keys come first, once an update, even with no frame due; then its frames") {
        launcher_run run({});
        probe p(demoscene::mode_13h);
        step(p, 0.1f, neutrino::key::c);
        std::vector <std::string> expected{"keys c"};
        expected.insert(expected.end(), 7, "frame");
        CHECK(p.log == expected);
        p.log.clear();
        step(p, 0.0f);
        CHECK(p.log == std::vector <std::string>{"keys"});
    }

    TEST_CASE("frame_start::clear gives each frame a cleared screen; keep, the screen as the frame before left it") {
        launcher_run run({});
        probe cleared(demoscene::window_320x240, frame_start::clear);
        cleared.screen().set_palette_color(7, neutrino::color(1, 2, 3));
        step(cleared, 0.1f);
        CHECK(cleared.frames() == 6);
        CHECK(cleared.found_cleared);
        CHECK(cleared.screen().pixels().front() == 7);              // shown as the last frame left it
        CHECK(cleared.screen().get_palette_color(7) == neutrino::color(1, 2, 3));   // the palette stays
        probe kept(demoscene::window_320x240);
        step(kept, 0.1f);
        CHECK(kept.frames() == 6);
        CHECK_FALSE(kept.found_cleared);
        text_probe text_cleared(frame_start::clear);
        step(text_cleared, 0.1f);
        CHECK(text_cleared.found_cleared);
        text_probe text_kept;
        step(text_kept, 0.1f);
        CHECK_FALSE(text_kept.found_cleared);
    }

    TEST_CASE("a frame's time is the frames before it and the display's frames a second") {
        launcher_run run({});
        probe p(demoscene::window_320x240);
        CHECK(p.time() == frame_time{0, 60});
        step(p, 0.1f);
        REQUIRE(p.times.size() == 6);
        for (std::size_t i = 0; i < p.times.size(); ++i) {
            CAPTURE(i);
            CHECK(p.times[i] == frame_time{i, 60});
        }
        CHECK(p.time() == frame_time{6, 60});                       // the next frame's
        text_probe text;
        step(text, 0.1f);
        CHECK(text.time() == frame_time{7, 70});
    }

    TEST_CASE("the families' clocks from a frame's time: RETRO's deltatime, oldskewlish's milliseconds and step") {
        static_assert(demoscene::seconds_since_last_frame({0, 60}) == 0.0);
        static_assert(demoscene::seconds_since_last_frame({1, 60}) == 1.0 / 60.0);
        static_assert(demoscene::seconds_since_last_frame({500, 60}) == 1.0 / 60.0);
        static_assert(demoscene::milliseconds_since_start({0, 70}) == 0);
        static_assert(demoscene::milliseconds_since_start({1, 70}) == 14);         // 14.28..., truncated
        static_assert(demoscene::milliseconds_since_start({7, 70}) == 100);
        static_assert(demoscene::milliseconds_since_start({1, 60}) == 16);
        static_assert(demoscene::milliseconds_since_start({3600 * 70, 70}) == 3600000);
        static_assert(demoscene::milliseconds_since_last_frame({0, 70}) == 0.0f);
        static_assert(demoscene::milliseconds_since_last_frame({1, 70}) == 1000.0f / 70.0f);
        static_assert(demoscene::milliseconds_since_last_frame({9, 60}) == 1000.0f / 60.0f);
        CHECK(demoscene::milliseconds_since_start({1, 70}) == 14);
    }

    TEST_CASE("new_screen makes the screen again as its display starts it") {
        launcher_run run({});
        probe p(demoscene::mode_13h);
        step(p, 0.1f);
        p.screen().set_palette_color(1, neutrino::color(1, 2, 3));
        p.screen().set_max_scan_line(3);
        demoscene::screen& made = p.new_screen();
        CHECK(&made == &p.screen());
        CHECK(std::ranges::count(p.screen().pixels(), std::uint8_t{0}) == 320 * 200);
        CHECK(p.screen().get_palette_color(1) == neutrino::vga_palette().get_color(1));
        // the maximum scan line too: row y is shown on picture row y
        p.screen().set_palette_color(1, neutrino::color(255, 255, 255));
        std::ranges::fill(p.screen().row(1), 1);
        const std::vector <neutrino::color> px = drawn(run, p, {320, 200});
        CHECK(px[0] == neutrino::color(0, 0, 0));
        CHECK(px[320] == neutrino::color(255, 255, 255));
        CHECK(px[640] == neutrino::color(0, 0, 0));
        text_probe text;
        text.screen().cell(5, 5).character = 'B';
        const demoscene::text_mode_canvas& again = text.new_screen();
        CHECK(&again == &text.screen());
        CHECK(text.screen().cell(5, 5) == demoscene::text_cell{});      // a blank: ' ', light grey
    }

    TEST_CASE("render shows the screen") {
        launcher_run run({});
        probe p(demoscene::mode_13h);
        step(p, 1.5f / 70.0f);
        const std::vector <neutrino::color> px = drawn(run, p, {320, 200});
        const neutrino::color grey = neutrino::vga_palette().get_color(7);
        CHECK(px.front() == grey);
        CHECK(px.back() == grey);
        CHECK(std::ranges::count(px, grey) == 2);
    }

    TEST_CASE("a text screen's frames are its vertical retraces: the cursor blinks 8 on, 8 off") {
        launcher_run run({});                   // the screen's canvas needs the application
        text_probe text;                        // 80x25: the cursor on rows 13-14 of cell 0, light grey
        const auto cursor_lit = [&text] {
            text.screen().scan_out();
            return shows(text.screen(), 0, 13, ega(7));
        };
        CHECK(cursor_lit());
        step(text, 0.1f);                       // 7 retraces: on
        CHECK(cursor_lit());
        step(text, 0.05f);                      // 10: off
        CHECK_FALSE(cursor_lit());
        step(text, 0.05f);                      // 14: off
        CHECK_FALSE(cursor_lit());
        step(text, 0.05f);                      // 17: on
        CHECK(cursor_lit());
    }
}
