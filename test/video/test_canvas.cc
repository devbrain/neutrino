//
// Tests for neutrino::canvas: CPU pixels the program draws on with the canvas's members, and
// present()s onto the GPU target bound now.
//
// What is on the canvas is read with get_pixel / get_index; what present() shows is read back
// from a TARGET texture it is presented into, never the window.
//
#include <doctest/doctest.h>

#include <neutrino/video/canvas.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/image/palette_builder.hh>
#include <neutrino/video/painter/draw_curves.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"
#include "video/canvas/canvas_core.hh"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <exception>
#include <initializer_list>
#include <numbers>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    // Index calls and numbers do not compile on an RGBA canvas.
    template <typename C>
    concept reads_entries = requires(C& c) { c.get_index(0, 0); };
    template <typename C>
    concept draws_entries = requires(C& c) { c.draw_point(0, 0, 4); };
    template <typename C>
    concept cycles = requires(C& c) { c.cycle_palette(0, 1); };
    template <typename C>
    concept sets_entries = requires(C& c) { c.set_palette_color(0, colors::red); };
    static_assert(reads_entries <indexed_canvas> && !reads_entries <rgba_canvas>);
    static_assert(draws_entries <indexed_canvas> && !draws_entries <rgba_canvas>);
    static_assert(cycles <indexed_canvas> && !cycles <rgba_canvas>);
    static_assert(sets_entries <indexed_canvas> && !sets_entries <rgba_canvas>);
    // A palette entry is an integer: a float or a bool does not convert, so a thickness put
    // where the colour goes does not compile.
    static_assert(std::is_convertible_v <int, pixel_color>);
    static_assert(std::is_convertible_v <std::uint8_t, pixel_color>);
    static_assert(std::is_convertible_v <std::size_t, pixel_color>);
    static_assert(!std::is_convertible_v <float, pixel_color>);
    static_assert(!std::is_convertible_v <double, pixel_color>);
    static_assert(!std::is_convertible_v <bool, pixel_color>);
    enum dos_colour { dos_black, dos_blue, dos_white = 15 };
    enum class scoped_colour { black };
    static_assert(std::is_convertible_v <dos_colour, pixel_color>);
    static_assert(!std::is_convertible_v <scoped_colour, pixel_color>);
    template <typename C>
    concept crosses_without_colour = requires(C& c) { c.draw_cross(point{5, 5}, 10, 2.5f); };
    static_assert(!crosses_without_colour <indexed_canvas>);
    // A temporary canvas's pixels are not locked.
    template <typename C>
    concept locks_temporaries = requires { C::create(dim{1, 1}).lock(); };
    static_assert(!locks_temporaries <indexed_canvas> && !locks_temporaries <rgba_canvas>);
    static_assert(std::is_same_v <indexed_canvas::color_type, pixel_color>);
    static_assert(std::is_same_v <rgba_canvas::color_type, color>);
    static_assert(!std::is_copy_constructible_v <indexed_canvas>);
    static_assert(std::is_nothrow_move_constructible_v <indexed_canvas>);

    [[nodiscard]] palette palette_of(std::initializer_list <color> colours) {
        palette_builder b(static_cast <int>(colours.size()));
        int i = 0;
        for (const color& c : colours) {
            b.set(i++, c);
        }
        return std::move(b).build();
    }

    // Black, red, green, blue, white: entries 0-4; black past them.
    [[nodiscard]] palette five() {
        return palette_of({colors::black, colors::red, colors::green, colors::blue, colors::white});
    }

    [[nodiscard]] bool same_rgb(const color& a, const color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    }

    [[nodiscard]] color pixel_at(const image& img, int x, int y) {
        const auto c = img.get_pixel(x, y);
        REQUIRE(c.has_value());
        return *c;
    }

    [[nodiscard]] texture make_target(int w, int h) {
        auto t = texture::create(dim{w, h}, texture_access::target);
        REQUIRE(t.has_value());
        return std::move(*t);
    }

    template <image_kind K>
    [[nodiscard]] std::uint64_t uploads(const canvas <K>& c) {
        return detail::canvas_access::core(c).upload_count();
    }

    // An indexed picture of @p entries in a row, with @p pal.
    [[nodiscard]] image indexed_picture(const palette& pal, std::vector <std::uint8_t> entries) {
        indexed_image_builder b(dim{static_cast <int>(entries.size()), 1}, pal);
        for (std::size_t i = 0; i < entries.size(); ++i) {
            b.set(static_cast <int>(i), 0, entries[i]);
        }
        return std::move(b).build();
    }

    // How many pixels of @p c's row @p y hold entry @p entry.
    [[nodiscard]] int count_in_row(const indexed_canvas& c, int y, std::uint8_t entry) {
        int n = 0;
        for (int x = 0; x < c.size().width; ++x) {
            n += c.get_index(x, y) == entry ? 1 : 0;
        }
        return n;
    }

    // How many pixels of @p c hold entry @p entry.
    [[nodiscard]] int count_of(const indexed_canvas& c, std::uint8_t entry) {
        int n = 0;
        for (int y = 0; y < c.size().height; ++y) {
            n += count_in_row(c, y, entry);
        }
        return n;
    }
}

TEST_SUITE("canvas") {
    TEST_CASE("create: indexed with the VGA palette at entry 0, RGBA opaque black; sizes not positive refused") {
        // CPU pixels: made and drawn on with no application running.
        indexed_canvas vga = indexed_canvas::create(dim{4, 3});
        CHECK(vga.size() == dim{4, 3});
        CHECK(vga.get_index(3, 2) == 0);
        CHECK(vga.get_palette_color(1) == vga_palette().get_color(1));
        CHECK(vga.get_palette_color(255) == vga_palette().get_color(255));
        rgba_canvas rgba = rgba_canvas::create(dim{2, 2});
        CHECK(rgba.get_pixel(1, 1) == color{0, 0, 0, 255});
        CHECK_THROWS_AS((void) indexed_canvas::create(dim{0, 3}), std::invalid_argument);
        CHECK_THROWS_AS((void) rgba_canvas::create(dim{3, -1}), std::invalid_argument);
    }

    TEST_CASE("create with a palette: its colours are entries 0 up, black past them; a bad palette is refused") {
        indexed_canvas c = indexed_canvas::create(dim{2, 2}, five());
        CHECK(c.get_palette_color(2) == colors::green);
        CHECK(c.get_palette_color(4) == colors::white);
        CHECK(c.get_palette_color(5) == color{0, 0, 0, 255});
        CHECK(c.get_palette_color(255) == color{0, 0, 0, 255});
        CHECK_THROWS_AS((void) indexed_canvas::create(dim{2, 2}, palette{}), std::invalid_argument);
        auto big = palette::create(257);
        REQUIRE(big.has_value());
        CHECK_THROWS_AS((void) indexed_canvas::create(dim{2, 2}, *big), std::invalid_argument);
        CHECK_THROWS_AS((void) pixel_color(256), std::invalid_argument);
        CHECK_THROWS_AS((void) pixel_color(-1), std::invalid_argument);
        CHECK_THROWS_AS((void) pixel_color(std::size_t{300}), std::invalid_argument);
        CHECK_THROWS_AS((void) pixel_color(-1LL << 40), std::invalid_argument);
        CHECK(pixel_color(std::uint8_t{255}).index() == 255);
        CHECK(pixel_color(dos_white).index() == 15);
        enum wide_colour : long long { too_far = 1LL << 40 };
        CHECK_THROWS_AS((void) pixel_color(too_far), std::invalid_argument);
        CHECK(pixel_color(0).is_index());
        CHECK_FALSE(pixel_color(colors::red).is_index());
    }

    TEST_CASE("an indexed canvas writes entries as they are and colours as the nearest entry") {
        indexed_canvas c = indexed_canvas::create(dim{8, 8}, five());
        c.draw_point(1, 1, 3);
        c.draw_point(point{2, 1}, color{250, 10, 10, 255});
        c.draw_point(3, 1, 7);
        CHECK(c.get_index(1, 1) == 3);
        CHECK(c.get_pixel(1, 1) == colors::blue);
        CHECK(c.get_index(2, 1) == 1);
        CHECK(c.get_index(3, 1) == 7);
        c.clear(2);
        CHECK(count_of(c, 2) == 64);
        c.clear();
        CHECK(count_of(c, 0) == 64);
        // Outside: nothing drawn, transparent black and entry 0 read.
        c.draw_point(-1, 0, 4);
        c.draw_point(8, 0, 4);
        CHECK(count_of(c, 4) == 0);
        CHECK(c.get_pixel(-1, 0) == color{0, 0, 0, 0});
        CHECK(c.get_index(0, 8) == 0);
    }

    TEST_CASE("an RGBA canvas stores colours, alpha included") {
        rgba_canvas c = rgba_canvas::create(dim{4, 4});
        c.draw_point(1, 2, color{10, 20, 30, 40});
        CHECK(c.get_pixel(1, 2) == color{10, 20, 30, 40});
        c.clear(colors::red);
        CHECK(c.get_pixel(3, 3) == colors::red);
        c.clear();
        CHECK(c.get_pixel(0, 0) == color{0, 0, 0, 255});
        CHECK(c.get_pixel(4, 0) == color{0, 0, 0, 0});
    }

    TEST_CASE("the basic shapes: a rectangle spans its corners, either diagonal; fills cover outlines") {
        indexed_canvas c = indexed_canvas::create(dim{16, 16}, five());
        c.draw_rect_fill(5, 5, 1, 1, 1);
        CHECK(c.get_index(1, 1) == 1);
        CHECK(c.get_index(4, 4) == 1);
        CHECK(count_of(c, 1) == 16);
        c.draw_rect(rect{1, 1, 4, 4}, 2);
        CHECK(c.get_index(1, 1) == 2);
        CHECK(c.get_index(2, 2) == 1);
        c.clear();
        c.draw_line(0, 0, 15, 0, 3);
        CHECK(count_in_row(c, 0, 3) == 16);
        c.clear();
        c.draw_line(line{point{0, 1}, point{15, 1}}, 2);
        CHECK(count_in_row(c, 1, 2) == 16);
        c.clear();
        c.draw_circle_fill(8, 8, 3, 4);
        c.draw_circle(point{8, 8}, 3, 1);
        CHECK(c.get_index(8, 8) == 4);
        CHECK(c.get_index(8, 5) == 1);
        CHECK(c.get_index(8, 4) == 0);
        c.clear();
        c.draw_circle_fill(circle{8, 8, 3}, 4);
        c.draw_circle(circle{8, 8, 3}, 1);
        CHECK(c.get_index(8, 8) == 4);
        CHECK(c.get_index(8, 11) == 1);
        CHECK(c.get_index(8, 12) == 0);
        c.clear();
        c.draw_triangle_fill(0, 0, 10, 0, 0, 10, 2);
        c.draw_triangle(point{0, 0}, point{10, 0}, point{0, 10}, 3);
        CHECK(c.get_index(0, 0) == 3);
        CHECK(c.get_index(2, 2) == 2);
        CHECK(c.get_index(9, 9) == 0);
    }

    TEST_CASE("the painter's shapes: thick, dashed, dotted and aa lines, arrows, crosses, polylines and polygons") {
        indexed_canvas c = indexed_canvas::create(dim{40, 40}, five());
        c.draw_line_thick(5, 10, 30, 10, 5.0f, 1);
        CHECK(c.get_index(15, 8) == 1);
        CHECK(c.get_index(15, 12) == 1);
        CHECK(c.get_index(15, 13) == 0);
        c.draw_line_thick(line{point{5, 30}, point{30, 30}}, 3.0f, 2);
        CHECK(c.get_index(15, 29) == 2);
        CHECK(c.get_index(15, 31) == 2);
        CHECK(c.get_index(15, 32) == 0);
        c.clear();
        c.draw_line_dashed(point{0, 0}, point{39, 0}, 4, 4, 2);
        CHECK(count_in_row(c, 0, 2) == 20);
        CHECK(c.get_index(0, 0) == 2);
        CHECK(c.get_index(4, 0) == 0);
        c.draw_line_dashed(line{point{0, 1}, point{39, 1}}, 2, 6, 2);
        CHECK(count_in_row(c, 1, 2) == 10);
        c.clear();
        c.draw_line_dotted(point{0, 0}, point{39, 0}, 4, 2);
        CHECK(count_in_row(c, 0, 2) == 10);
        c.draw_line_dotted(line{point{0, 1}, point{39, 1}}, 5, 2);
        CHECK(count_in_row(c, 1, 2) == 8);
        c.clear();
        c.draw_line_aa(0, 0, 39, 13, colors::white);
        const int aa_lit = count_of(c, 4);
        CHECK(aa_lit > 0);
        c.clear();
        c.draw_line_aa(line{point{0, 0}, point{39, 13}}, colors::white);
        CHECK(count_of(c, 4) == aa_lit);
        c.clear();
        c.draw_arrow(point{5, 20}, point{35, 20}, 8, 30.0f, 3);
        CHECK(c.get_index(20, 20) == 3);
        CHECK(c.get_index(31, 18) == 3);
        c.clear();
        c.draw_arrow(line{point{5, 20}, point{35, 20}}, 8, 30.0f, 3);
        CHECK(c.get_index(20, 20) == 3);
        CHECK(c.get_index(20, 21) == 0);
        c.clear();
        c.draw_arrow(line{point{5, 20}, point{35, 20}}, 8, 30.0f, 3.0f, 3);
        CHECK(c.get_index(20, 19) == 3);
        CHECK(c.get_index(20, 21) == 3);
        CHECK(c.get_index(20, 18) == 0);
        CHECK(c.get_index(20, 22) == 0);
        c.clear();
        c.draw_cross(point{20, 20}, 10, 2.0f, 4);
        CHECK(c.get_index(20, 20) == 4);
        CHECK(c.get_index(16, 16) == 4);
        c.clear();
        const std::array <point, 3> corners{{{2, 2}, {30, 2}, {2, 30}}};
        c.draw_polyline(corners, 1);
        CHECK(c.get_index(16, 2) == 1);
        CHECK(c.get_index(2, 16) == 0);
        c.draw_polyline(corners, 1, closed::yes);
        CHECK(c.get_index(2, 16) == 1);
        c.clear();
        c.fill_polygon(corners, 2);
        CHECK(c.get_index(6, 6) == 2);
        CHECK(c.get_index(28, 28) == 0);
        // As the painter fills: the pixels whose centres lie inside, so the corners (0, 0) and
        // (4, 4) fill 4 x 4, as draw_rect_fill fills that rectangle.
        c.clear();
        const std::array <point, 4> square{{{0, 0}, {4, 0}, {4, 4}, {0, 4}}};
        c.fill_polygon(square, 1);
        CHECK(count_of(c, 1) == 16);
        CHECK(c.get_index(3, 3) == 1);
        CHECK(c.get_index(4, 0) == 0);
        CHECK(c.get_index(0, 4) == 0);
        // Centres on the long edge, the polygon to its left, are outside; at render
        // positions the corners are where they are.
        c.clear();
        const std::array <point, 3> half{{{0, 0}, {4, 0}, {0, 4}}};
        c.fill_polygon(half, 1);
        CHECK(count_of(c, 1) == 6);
        CHECK(c.get_index(2, 0) == 1);
        CHECK(c.get_index(3, 0) == 0);
        c.clear();
        const std::array <render_pos, 4> shifted{{{0.5f, 0.5f}, {4.5f, 0.5f}, {4.5f, 4.5f}, {0.5f, 4.5f}}};
        c.fill_polygon(shifted, 1);
        CHECK(count_of(c, 1) == 16);
        CHECK(c.get_index(0, 0) == 1);
        CHECK(c.get_index(4, 4) == 0);
        // Polygons that share an edge share no pixel.
        c.clear();
        c.fill_polygon(half, 1);
        const std::array <point, 3> other_half{{{4, 0}, {4, 4}, {0, 4}}};
        c.fill_polygon(other_half, 2);
        CHECK(count_of(c, 1) == 6);
        CHECK(count_of(c, 2) == 10);
        // As the painter refuses: a point not finite, or a polygon that is not simple; corners all
        // on one line draw nothing.
        c.clear();
        const std::array <point, 4> bowtie{{{0, 0}, {8, 8}, {8, 0}, {0, 8}}};
        CHECK_THROWS((void) c.fill_polygon(bowtie, 1));
        const std::array <render_pos, 3> not_finite{{{0.0f, 0.0f}, {8.0f, 0.0f}, {std::nanf(""), 8.0f}}};
        CHECK_THROWS((void) c.fill_polygon(not_finite, 1));
        const std::array <point, 3> in_line{{{0, 0}, {4, 4}, {8, 8}}};
        c.fill_polygon(in_line, 1);
        CHECK(count_of(c, 1) == 0);
        // A curve and an ellipse, drawn through the painter's points.
        c.clear();
        c.draw_polyline(cubic_bezier(render_pos{2.0f, 20.0f}, render_pos{12.0f, 2.0f}, render_pos{28.0f, 38.0f},
                                     render_pos{38.0f, 20.0f}), 3);
        CHECK(c.get_index(2, 20) == 3);
        CHECK(c.get_index(38, 20) == 3);
        c.clear();
        c.fill_polygon(ellipse(render_pos{20.0f, 20.0f}, 15.0f, 6.0f), 4);
        CHECK(c.get_index(20, 20) == 4);
        CHECK(c.get_index(33, 20) == 4);
        CHECK(c.get_index(20, 28) == 0);
        // Too few points draw nothing.
        c.clear();
        c.draw_polyline(std::span <const point>(corners.data(), 1), 1);
        c.fill_polygon(std::span <const point>(corners.data(), 2), 1);
        CHECK(count_of(c, 1) == 0);
    }

    TEST_CASE("fill_polygon fills the pixels the painter's fill_polygon fills") {
        test::test_application app("canvas polygon parity");
        constexpr int w = 48;
        constexpr int h = 40;
        std::vector <std::vector <point>> polygons{
            {{0, 0}, {4, 0}, {0, 4}},
            {{3, 2}, {40, 7}, {22, 37}},
            {{2, 2}, {30, 2}, {30, 20}, {16, 8}, {2, 20}},
            {{5, 30}, {12, 4}, {20, 30}, {28, 4}, {36, 30}, {44, 38}, {1, 38}},
            {{-5, -5}, {60, 10}, {10, 60}},
        };
        // Star-shaped polygons about the middle, so simple, from random corners.
        std::mt19937 gen(31);
        std::uniform_real_distribution <float> turn(0.0f, 2.0f * std::numbers::pi_v <float>);
        std::uniform_int_distribution <int> reach(3, 22);
        for (int i = 0; i < 12; ++i) {
            std::vector <std::pair <float, point>> around;
            for (int k = 0; k < 7; ++k) {
                const float a = turn(gen);
                const float r = static_cast <float>(reach(gen));
                around.emplace_back(a, point{24 + static_cast <int>(std::lround(r * std::cos(a))),
                                             20 + static_cast <int>(std::lround(r * std::sin(a)))});
            }
            std::sort(around.begin(), around.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            std::vector <point> corners;
            for (const auto& [a, p] : around) {
                if (corners.empty() || !(corners.back() == p)) {
                    corners.push_back(p);
                }
            }
            polygons.push_back(corners);
        }
        texture target = make_target(w, h);
        for (std::size_t i = 0; i < polygons.size(); ++i) {
            CAPTURE(i);
            const std::span <const point> corners(polygons[i]);
            rgba_canvas c = rgba_canvas::create(dim{w, h});
            try {
                c.fill_polygon(corners, colors::white);
            } catch (const std::exception&) {
                // Not simple after all: the painter refuses it too.
                WITH_TARGET(target, colors::black) {
                    CHECK_THROWS(fill_polygon(corners, colors::white));
                }
                continue;
            }
            WITH_TARGET(target, colors::black) {
                fill_polygon(corners, colors::white);
            }
            const image painted = target.to_image();
            int differ = 0;
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    const bool by_painter = same_rgb(pixel_at(painted, x, y), colors::white);
                    const bool by_canvas = c.get_pixel(x, y) == colors::white;
                    differ += by_painter != by_canvas ? 1 : 0;
                }
            }
            CHECK(differ == 0);
        }
    }

    TEST_CASE("draw_text: the CGA 8x8 font, scaled; a scale under 1 is refused") {
        indexed_canvas c = indexed_canvas::create(dim{32, 32}, five());
        c.draw_text(0, 0, "I", 4);
        const int lit = count_of(c, 4);
        CHECK(lit > 0);
        c.clear();
        c.draw_text(point{0, 0}, "I", 4, 2);
        CHECK(count_of(c, 4) == 4 * lit);
        c.clear();
        c.draw_text(0, 0, "I\nI", 4);
        CHECK(count_of(c, 4) == 2 * lit);
        CHECK_THROWS((void) c.draw_text(0, 0, "I", 4, 0));
    }

    TEST_CASE("the palette calls recolour; fade_palette changes only what is shown") {
        indexed_canvas c = indexed_canvas::create(dim{2, 2}, five());
        c.draw_point(0, 0, 1);
        c.set_palette_color(1, colors::yellow);
        CHECK(c.get_pixel(0, 0) == colors::yellow);
        c.cycle_palette(1, 3);
        CHECK(c.get_palette_color(2) == colors::yellow);
        CHECK(c.get_palette_color(1) == colors::blue);
        c.cycle_palette(1, 3, -1);
        CHECK(c.get_palette_color(1) == colors::yellow);
        c.fade_palette(colors::white, 255);
        CHECK(c.get_pixel(0, 0) == colors::yellow);
        c.set_palette(palette_of({colors::red, colors::green}));
        CHECK(c.get_palette_color(0) == colors::red);
        CHECK(c.get_palette_color(4) == color{0, 0, 0, 255});
        CHECK(c.get_index(0, 0) == 1);
        CHECK_THROWS((void) c.set_palette_color(256, colors::red));
        CHECK_THROWS((void) c.get_palette_color(-1));
        CHECK_THROWS((void) c.get_palette_color(256));
        CHECK_THROWS((void) c.cycle_palette(3, 1));
        CHECK_THROWS((void) c.cycle_palette(-1, 2));
        CHECK_THROWS((void) c.cycle_palette(0, 256));
        CHECK_THROWS_AS((void) c.set_palette(palette{}), std::invalid_argument);
    }

    TEST_CASE("draw_image keeps the entries of a picture made for the palette as given or as it is now") {
        indexed_canvas c = indexed_canvas::create(dim{4, 4},
                                                  palette_of({colors::black, colors::red, colors::green, colors::blue,
                                                              colors::black}));
        c.clear(3);
        c.cycle_palette(1, 2);
        c.set_palette_color(4, colors::red);
        // Made with the palette as given: entry 4 is black, as entry 0 is.
        c.draw_image(0, 0, indexed_picture(palette_of({colors::black, colors::red, colors::green, colors::blue,
                                                       colors::black}), {1, 2, 4}));
        CHECK(c.get_index(0, 0) == 1);
        CHECK(c.get_index(1, 0) == 2);
        CHECK(c.get_index(2, 0) == 4);
        // Made with the palette as it is now.
        std::vector <color> now;
        for (int i = 0; i < 5; ++i) {
            now.push_back(c.get_palette_color(i));
        }
        palette_builder current(5);
        current.set(0, now);
        // Entries 2 and 4 are both red now: as colours they would be one entry.
        c.draw_image(point{0, 1}, indexed_picture(std::move(current).build(), {4, 2, 1}));
        CHECK(c.get_index(0, 1) == 4);
        CHECK(c.get_index(1, 1) == 2);
        CHECK(c.get_index(2, 1) == 1);
        // Made with another palette: by colour, to the nearest entry.
        c.draw_image(0, 2, indexed_picture(palette_of({colors::blue, color{1, 2, 3, 255}, colors::red}), {0, 1, 2}));
        CHECK(c.get_index(0, 2) == 3);
        CHECK(c.get_index(1, 2) == 0);
        CHECK(c.get_index(2, 2) == 2);
        // set_palette() gives the palette art is made with again.
        c.set_palette(palette_of({colors::black, colors::white, colors::white}));
        c.draw_image(0, 3, indexed_picture(palette_of({colors::black, colors::white, colors::white}), {2}));
        CHECK(c.get_index(0, 3) == 2);
        // ... and keeps it after the palette changes: entries 1 and 2, both white, stay apart.
        c.set_palette_color(0, colors::blue);
        c.draw_image(1, 3, indexed_picture(palette_of({colors::black, colors::white, colors::white}), {2, 1}));
        CHECK(c.get_index(1, 3) == 2);
        CHECK(c.get_index(2, 3) == 1);
    }

    TEST_CASE("the pixel modes: none writes as it is, blend mixes, the alpha test leaves out, the function decides") {
        rgba_canvas c = rgba_canvas::create(dim{4, 1});
        c.clear(colors::blue);
        c.draw_point(0, 0, color{255, 0, 0, 128});
        CHECK(c.get_pixel(0, 0) == color{255, 0, 0, 128});
        c.set_blend_mode(blend_mode::blend);
        c.draw_point(1, 0, color{255, 0, 0, 128});
        const color mixed = c.get_pixel(1, 0);
        CHECK(mixed.r > 100);
        CHECK(mixed.b > 100);
        c.set_blend_mode(blend_mode::none);
        c.set_alpha_test(true);
        c.draw_point(2, 0, color{255, 0, 0, 254});
        CHECK(c.get_pixel(2, 0) == colors::blue);
        c.set_alpha_test(false);
        c.set_draw_alpha(0);
        c.set_blend_mode(blend_mode::blend);
        c.draw_point(2, 0, colors::red);
        CHECK(c.get_pixel(2, 0) == colors::blue);
        c.set_draw_alpha(255);
        c.set_draw_function([](int x, int, const color&, const color& under) {
            return color{static_cast <std::uint8_t>(x * 10), under.g, under.b, 255};
        });
        c.draw_point(3, 0, colors::red);
        CHECK(c.get_pixel(3, 0) == color{30, 0, 255, 255});
        c.set_draw_function({});
        c.draw_point(3, 0, colors::red);
        CHECK(c.get_pixel(3, 0) == colors::red);
    }

    TEST_CASE("lock: rows of entries or RGBA8888 values; WITH_PIXELS locks for a block") {
        indexed_canvas c = indexed_canvas::create(dim{5, 3}, five());
        {
            auto px = c.lock();
            CHECK(px.width() == 5);
            CHECK(px.height() == 3);
            CHECK(px.row(2).size() == 5u);
            px.row(2)[4] = 3;
        }
        CHECK(c.get_index(4, 2) == 3);
        WITH_PIXELS(c, px) {
            for (int y = 0; y < px.height(); ++y) {
                for (auto& entry : px.row(y)) {
                    entry = 2;
                }
            }
        }
        CHECK(count_of(c, 2) == 15);
        rgba_canvas rgba = rgba_canvas::create(dim{2, 2});
        WITH_PIXELS(rgba, px) {
            px.row(1)[0] = to_rgba32(color{1, 2, 3, 4});
        }
        CHECK(rgba.get_pixel(0, 1) == color{1, 2, 3, 4});
    }

    TEST_CASE("WITH_PIXELS locks a streaming texture too, uploaded when the block ends") {
        test::test_application app("canvas with_pixels texture");
        auto stream = texture::create(dim{2, 1}, texture_access::streaming);
        REQUIRE(stream.has_value());
        WITH_PIXELS(*stream, px) {
            px.row(0)[0] = to_rgba32(colors::red);
            px.row(0)[1] = to_rgba32(colors::green);
        }
        texture target = make_target(2, 1);
        WITH_TARGET(target, colors::black) {
            draw_texture(*stream);
        }
        const image shown = target.to_image();
        CHECK(same_rgb(pixel_at(shown, 0, 0), colors::red));
        CHECK(same_rgb(pixel_at(shown, 1, 0), colors::green));
    }

    TEST_CASE("present: shows the canvas on the bound target, uploading only what changed") {
        test::test_application app("canvas present");
        indexed_canvas c = indexed_canvas::create(dim{4, 2}, five());
        c.draw_rect_fill(rect{0, 0, 2, 2}, 1);
        c.draw_rect_fill(rect{2, 0, 2, 2}, colors::blue);
        texture target = make_target(4, 2);
        WITH_TARGET(target, colors::white) {
            c.present();
        }
        CHECK(uploads(c) == 1);
        image shown = target.to_image();
        CHECK(same_rgb(pixel_at(shown, 0, 0), colors::red));
        CHECK(same_rgb(pixel_at(shown, 3, 1), colors::blue));
        // Unchanged: no upload. A palette change shows with no upload.
        c.set_palette_color(1, colors::green);
        WITH_TARGET(target, colors::white) {
            c.present();
        }
        CHECK(uploads(c) == 1);
        shown = target.to_image();
        CHECK(same_rgb(pixel_at(shown, 0, 0), colors::green));
        // The fade shows; get_pixel does not see it.
        c.fade_palette(colors::white, 255);
        WITH_TARGET(target, colors::black) {
            c.present();
        }
        shown = target.to_image();
        CHECK(same_rgb(pixel_at(shown, 3, 0), colors::white));
        CHECK(c.get_pixel(3, 0) == colors::blue);
        c.fade_palette(colors::white, 0);
        // A change uploads once more.
        c.draw_point(0, 0, 4);
        WITH_TARGET(target, colors::black) {
            c.present();
        }
        CHECK(uploads(c) == 2);
        shown = target.to_image();
        CHECK(same_rgb(pixel_at(shown, 0, 0), colors::white));
        CHECK(same_rgb(pixel_at(shown, 1, 0), colors::green));
    }

    TEST_CASE("present(dst) stretches the canvas, each pixel a block; under the painter's blend") {
        test::test_application app("canvas present dst");
        rgba_canvas c = rgba_canvas::create(dim{2, 1});
        c.draw_point(0, 0, colors::red);
        c.draw_point(1, 0, color{0, 0, 255, 0});
        texture target = make_target(8, 4);
        WITH_TARGET(target, colors::green) {
            c.present(rect{0, 0, 8, 4});
        }
        const image shown = target.to_image();
        CHECK(same_rgb(pixel_at(shown, 0, 0), colors::red));
        CHECK(same_rgb(pixel_at(shown, 3, 3), colors::red));
        // The painter's default blend: the transparent pixel leaves the green.
        CHECK(same_rgb(pixel_at(shown, 4, 0), colors::green));
        CHECK(same_rgb(pixel_at(shown, 7, 3), colors::green));
    }

    TEST_CASE("present(): over the whole target, whatever its size; within the painter's clip") {
        test::test_application app("canvas present whole");
        rgba_canvas c = rgba_canvas::create(dim{2, 1});
        c.draw_point(0, 0, colors::red);
        c.draw_point(1, 0, colors::blue);
        texture target = make_target(8, 4);
        WITH_TARGET(target, colors::green) {
            c.present();
        }
        image shown = target.to_image();
        CHECK(same_rgb(pixel_at(shown, 0, 0), colors::red));
        CHECK(same_rgb(pixel_at(shown, 3, 3), colors::red));
        CHECK(same_rgb(pixel_at(shown, 4, 0), colors::blue));
        CHECK(same_rgb(pixel_at(shown, 7, 3), colors::blue));
        painter_state clipped = get_painter_state();
        clipped.clip = rect{2, 1, 4, 2};
        WITH_TARGET(target, colors::green) {
            WITH_STATE(clipped) {
                c.present();
            }
        }
        shown = target.to_image();
        CHECK(same_rgb(pixel_at(shown, 2, 1), colors::red));
        CHECK(same_rgb(pixel_at(shown, 5, 2), colors::blue));
        CHECK(same_rgb(pixel_at(shown, 1, 1), colors::green));
        CHECK(same_rgb(pixel_at(shown, 6, 2), colors::green));
        CHECK(same_rgb(pixel_at(shown, 3, 0), colors::green));
        CHECK(same_rgb(pixel_at(shown, 3, 3), colors::green));
    }

    TEST_CASE("a lock keeps its pixels: a canvas assigned meanwhile is neither written nor unlocked by it") {
        test::test_application app("canvas lock outlives");
        indexed_canvas c = indexed_canvas::create(dim{2, 2}, five());
        WITH_PIXELS(c, px) {
            c = indexed_canvas::create(dim{2, 2}, five());
            px.row(0)[0] = 4;
        }
        CHECK(c.get_index(0, 0) == 0);
        // The lock ended on the pixels it locked: the new canvas was never locked, so it shows.
        texture target = make_target(2, 2);
        WITH_TARGET(target) {
            CHECK_NOTHROW(c.present());
        }
        CHECK(uploads(c) == 1);
        WITH_PIXELS(c, px) {
            texture other = make_target(2, 2);
            WITH_TARGET(other) {
                CHECK_THROWS(c.present());
            }
        }
    }

    TEST_CASE("uploads: a picture drawn or a lock since the last present uploads; draws reaching no pixel do not") {
        test::test_application app("canvas no-op draws");
        indexed_canvas c = indexed_canvas::create(dim{2, 2}, five());
        texture target = make_target(2, 2);
        WITH_TARGET(target) {
            c.present();
        }
        REQUIRE(uploads(c) == 1);
        const std::array <point, 1> one{{{0, 0}}};
        c.draw_polyline(one, 1);
        c.fill_polygon(one, 1);
        WITH_TARGET(target) {
            c.present();
        }
        CHECK(uploads(c) == 1);
        c.draw_image(0, 0, indexed_picture(five(), {3}));
        WITH_TARGET(target) {
            c.present();
        }
        CHECK(uploads(c) == 2);
        WITH_PIXELS(c, px) {
            px.row(1)[1] = 4;
        }
        WITH_TARGET(target) {
            c.present();
        }
        CHECK(uploads(c) == 3);
    }

    TEST_CASE("present refuses locked pixels, and outside a scene") {
        test::test_application app("canvas present refusals");
        indexed_canvas c = indexed_canvas::create(dim{2, 2});
        texture target = make_target(2, 2);
        WITH_TARGET(target) {
            auto px = c.lock();
            CHECK_THROWS((void) c.present());
        }
        CHECK(uploads(c) == 0);
        // The lock ended: present() shows what it wrote.
        WITH_PIXELS(c, px) {
            px.row(0)[0] = 12;
        }
        WITH_TARGET(target) {
            c.present();
        }
        CHECK(uploads(c) == 1);
        // Refused before anything goes up.
        c.draw_point(1, 1, 3);
        app.leave_scene();
        CHECK_THROWS((void) c.present());
        CHECK(uploads(c) == 1);
    }

    TEST_CASE("after a render device reset the next present uploads the pixels again") {
        test::test_application app("canvas device reset");
        indexed_canvas c = indexed_canvas::create(dim{2, 1}, five());
        c.draw_point(0, 0, 2);
        rgba_canvas rgba = rgba_canvas::create(dim{2, 1});
        rgba.draw_point(1, 0, colors::red);
        {
            // A target without a restorer would be lost at the reset: gone before it.
            texture before = make_target(2, 1);
            WITH_TARGET(before, colors::black) {
                c.present();
                rgba.present();
            }
        }
        REQUIRE(uploads(c) == 1);
        REQUIRE(uploads(rgba) == 1);
        SDL_Event reset{};
        reset.type = SDL_EVENT_RENDER_DEVICE_RESET;
        app.feed(reset);
        texture target = make_target(2, 1);
        WITH_TARGET(target, colors::black) {
            c.present();
        }
        CHECK(uploads(c) == 2);
        image shown = target.to_image();
        CHECK(same_rgb(pixel_at(shown, 0, 0), colors::green));
        // It still shares its palette.
        c.set_palette_color(2, colors::blue);
        WITH_TARGET(target, colors::black) {
            c.present();
        }
        CHECK(uploads(c) == 2);
        shown = target.to_image();
        CHECK(same_rgb(pixel_at(shown, 0, 0), colors::blue));
        WITH_TARGET(target) {
            rgba.present();
        }
        CHECK(uploads(rgba) == 2);
        shown = target.to_image();
        CHECK(same_rgb(pixel_at(shown, 1, 0), colors::red));
    }

    TEST_CASE("a canvas moves; one moved from fails ENFORCE") {
        indexed_canvas a = indexed_canvas::create(dim{2, 2}, five());
        a.draw_point(1, 1, 3);
        indexed_canvas b = std::move(a);
        CHECK(b.get_index(1, 1) == 3);
        CHECK_THROWS((void) a.size()); // NOLINT(bugprone-use-after-move): the refusal is tested
        a = indexed_canvas::create(dim{1, 1});
        CHECK(a.get_index(0, 0) == 0);
    }
}
