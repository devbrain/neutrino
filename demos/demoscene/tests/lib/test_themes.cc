//
// The gallery's themes: gradients, curves and banks written into a canvas's palette, the ramps
// the curves are built from, and entries shaded within a bank or picked by a brightness.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

#include <gallery/themes.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/image/palette_builder.hh>

namespace {
    using neutrino::color;

    bool same(const color& a, const color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }

    // A canvas whose every entry is grey 7, so the entries a call leaves can be told apart
    neutrino::indexed_canvas grey_canvas() {
        neutrino::indexed_canvas canvas = neutrino::indexed_canvas::create(neutrino::dim{4, 4});
        for (int i = 0; i < 256; ++i) {
            canvas.set_palette_color(i, color{7, 7, 7});
        }
        return canvas;
    }

    int count_grey(const neutrino::indexed_canvas& canvas) {
        int n = 0;
        for (int i = 0; i < 256; ++i) {
            n += same(canvas.get_palette_color(i), color{7, 7, 7}) ? 1 : 0;
        }
        return n;
    }
}

TEST_SUITE("demoscene::lib::themes") {
    TEST_CASE("set_palette_gradient: the stops' entries as palette_builder ramps them, the others kept") {
        neutrino::indexed_canvas canvas = grey_canvas();
        constexpr neutrino::palette_stop stops[] = {{10, {0, 0, 0}}, {20, {200, 100, 0}}, {30, {255, 255, 255}}};
        demoscene::set_palette_gradient(canvas, stops);

        neutrino::palette_builder builder(256);
        builder.ramp(stops);
        const neutrino::palette expected = std::move(builder).build();
        for (int i = 10; i <= 30; ++i) {
            CHECK(same(canvas.get_palette_color(i), expected.get_color(static_cast <std::size_t>(i))));
        }
        CHECK(same(canvas.get_palette_color(10), color{0, 0, 0}));
        CHECK(same(canvas.get_palette_color(20), color{200, 100, 0}));
        CHECK(same(canvas.get_palette_color(30), color{255, 255, 255}));
        CHECK(same(canvas.get_palette_color(9), color{7, 7, 7}));
        CHECK(same(canvas.get_palette_color(31), color{7, 7, 7}));
        CHECK(count_grey(canvas) == 256 - 21);

        // The list form, and a single stop: one entry
        demoscene::set_palette_gradient(canvas, {{200, {1, 2, 3}}});
        CHECK(same(canvas.get_palette_color(200), color{1, 2, 3}));
        CHECK(count_grey(canvas) == 256 - 22);
    }

    TEST_CASE("set_palette_gradient: no stops, stops out of order or outside the palette throw; the canvas is kept") {
        neutrino::indexed_canvas canvas = grey_canvas();
        CHECK_THROWS_AS(demoscene::set_palette_gradient(canvas, demoscene::palette_theme{}), std::runtime_error);
        CHECK_THROWS_AS(demoscene::set_palette_gradient(canvas, {{20, {255, 0, 0}}, {10, {0, 0, 255}}}),
                        std::runtime_error);
        CHECK_THROWS_AS(demoscene::set_palette_gradient(canvas, {{10, {255, 0, 0}}, {10, {0, 0, 255}}}),
                        std::runtime_error);
        CHECK_THROWS_AS(demoscene::set_palette_gradient(canvas, {{0, {255, 0, 0}}, {256, {0, 0, 255}}}),
                        std::runtime_error);
        CHECK_THROWS_AS(demoscene::set_palette_gradient(canvas, {{-1, {255, 0, 0}}, {5, {0, 0, 255}}}),
                        std::runtime_error);
        CHECK(count_grey(canvas) == 256);
    }

    TEST_CASE("set_palette_curve: t from 0 at the first entry to 1 at the last; one entry is t = 0") {
        neutrino::indexed_canvas canvas = grey_canvas();
        std::vector <float> ts;
        demoscene::set_palette_curve(canvas, 100, 104, [&ts](float t) {
            ts.push_back(t);
            return color{static_cast <std::uint8_t>(t * 200.0f), 0, 0};
        });
        CHECK(ts == std::vector <float>{0.0f, 0.25f, 0.5f, 0.75f, 1.0f});
        CHECK(same(canvas.get_palette_color(100), color{0, 0, 0}));
        CHECK(same(canvas.get_palette_color(102), color{100, 0, 0}));
        CHECK(same(canvas.get_palette_color(104), color{200, 0, 0}));
        CHECK(count_grey(canvas) == 256 - 5);

        ts.clear();
        demoscene::set_palette_curve(canvas, 7, 7, [&ts](float t) {
            ts.push_back(t);
            return color{1, 1, 1};
        });
        CHECK(ts == std::vector <float>{0.0f});
        CHECK(same(canvas.get_palette_color(7), color{1, 1, 1}));

        CHECK_THROWS_AS(demoscene::set_palette_curve(canvas, 9, 8, [](float) { return color{}; }),
                        std::invalid_argument);
    }

    TEST_CASE("set_palette_banks: three curves of 64 entries each, then grey from black at 192 to white") {
        neutrino::indexed_canvas canvas = grey_canvas();
        const demoscene::power_ramp red{{255.0f}};
        const demoscene::power_ramp green{{}, {255.0f}};
        const demoscene::power_ramp blue{{}, {}, {255.0f}};
        demoscene::set_palette_banks(canvas, {red, green, blue});
        CHECK(same(canvas.get_palette_color(0), color{0, 0, 0}));
        CHECK(same(canvas.get_palette_color(63), color{255, 0, 0}));
        CHECK(same(canvas.get_palette_color(64), color{0, 0, 0}));
        CHECK(same(canvas.get_palette_color(127), color{0, 255, 0}));
        CHECK(same(canvas.get_palette_color(191), color{0, 0, 255}));
        CHECK(same(canvas.get_palette_color(192), color{0, 0, 0}));
        CHECK(same(canvas.get_palette_color(255), color{255, 255, 255}));
        CHECK(count_grey(canvas) == 0);
    }

    TEST_CASE("shade_in_bank: the same bank, its level times the brightness, cut toward 0 and kept in 0 to 63") {
        CHECK(demoscene::shade_in_bank(64 + 40, 0.5f) == 64 + 20);
        CHECK(demoscene::shade_in_bank(64 + 5, 0.5f) == 64 + 2);
        CHECK(demoscene::shade_in_bank(192 + 63, 2.0f) == 192 + 63);
        CHECK(demoscene::shade_in_bank(128 + 10, -1.0f) == 128);
        CHECK(demoscene::shade_in_bank(30, 1.0f) == 30);
    }

    TEST_CASE("intensity_entry: 1 + 254 times the brightness, cut toward 0, kept in 1 to 255") {
        CHECK(demoscene::intensity_entry(0.0f) == 1);
        CHECK(demoscene::intensity_entry(0.5f) == 128);
        CHECK(demoscene::intensity_entry(0.999f) == 254);
        CHECK(demoscene::intensity_entry(1.0f) == 255);
        CHECK(demoscene::intensity_entry(-0.5f) == 1);
        CHECK(demoscene::intensity_entry(3.0f) == 255);
    }

    TEST_CASE("power_ramp: each channel base + scale · t^exponent, rounded and kept within 0 to 255") {
        CHECK(same(demoscene::red_gold_ramp(0.0f), color{0, 0, 0}));
        // Red 300 is cut to 255
        CHECK(same(demoscene::red_gold_ramp(1.0f), color{255, 210, 80}));
        // 150, 210 / 4 = 52.5 rounded away from 0, 80 / 8
        CHECK(same(demoscene::red_gold_ramp(0.5f), color{150, 53, 10}));
        CHECK(same(demoscene::pale_gold_ramp(1.0f), color{255, 220, 100}));
        const demoscene::power_ramp below{{100.0f, 1.0f, -50.0f}, {0.0f, 1.0f, 30.0f}, {10.0f, 0.5f}};
        CHECK(same(below(0.25f), color{0, 30, 5}));
    }

    TEST_CASE("sine_rainbow: three sines a third of a turn apart about the middle") {
        const demoscene::sine_rainbow rainbow;
        // 127.5 + 127.5 · sin(0), sin(2π/3), sin(4π/3)
        CHECK(same(rainbow(0.0f), color{128, 238, 17}));
        // A quarter turn: sin(π/2) = 1 on red
        CHECK(rainbow(0.25f).r == 255);
        const demoscene::sine_rainbow narrow{.turns = 2.0f, .middle = 100.0f, .amplitude = 20.0f};
        CHECK(narrow(0.125f).r == 120);
        CHECK(narrow(0.375f).r == 80);
    }

    TEST_CASE("hue_wheel: red, yellow, green, cyan, blue and magenta a sixth apart, wrapping both ways") {
        CHECK(same(demoscene::hue_wheel(0.0f), color{255, 0, 0}));
        CHECK(same(demoscene::hue_wheel(0.25f), color{127, 255, 0}));    // half way from yellow to green
        CHECK(same(demoscene::hue_wheel(0.5f), color{0, 255, 255}));
        CHECK(same(demoscene::hue_wheel(1.0f), color{255, 0, 0}));
        CHECK(same(demoscene::hue_wheel(1.5f), color{0, 255, 255}));
        // Below 0 it runs on backwards: half way from blue to magenta
        CHECK(same(demoscene::hue_wheel(-0.25f), color{128, 0, 255}));
    }
}
