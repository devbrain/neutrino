//
// Wide lines (painter.md §2.17, R58): draw_line, draw_polyline and draw_rect with line_params --
// width, gradients across and along, ends, corners, the scene's line pattern.
//
// The software renderer the tests run on cuts every vertex to whole pixels (SW_QueueGeometry in
// SDL_render_sw.c), so what is drawn through it is checked where the vertices are whole: lines
// along rows and columns. The geometry itself -- gradient bands, round ends and corners, spikes,
// no pixel covered twice -- is checked on the triangles the line is built of, drawn by a
// reference rasteriser the way a GPU draws them.
//
#include <doctest/doctest.h>

#include <neutrino/video/device.hh>
#include <neutrino/video/line_style.hh>
#include <neutrino/video/painter/draw_curves.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"
#include "video/painter/line_mesh.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    constexpr int target_size = 32;

    // A target to draw into, cleared to black; frame() reads it back.
    class target {
        public:
            target()
                : m_texture(make()), m_scope(m_texture.bind(colors::black)) {
            }

            [[nodiscard]] image frame() const {
                return get_renderer().read_pixels().value();
            }

        private:
            [[nodiscard]] static texture make() {
                auto t = texture::create(dim{target_size, target_size}, texture_access::target);
                REQUIRE(t.has_value());
                return std::move(*t);
            }

            texture m_texture;
            renderer_target_scope m_scope; // after m_texture: unbinds before it is destroyed
    };

    image drawn(const std::function <void()>& draw) {
        const target t;
        draw();
        return t.frame();
    }

    color at(const image& frame, int x, int y) {
        const auto px = frame.get_pixel(x, y);
        REQUIRE(px.has_value());
        return *px;
    }

    bool same_rgb(const color& a, const color& b, int tolerance = 0) {
        const auto close = [&](std::uint8_t p, std::uint8_t q) { return std::abs(int{p} - int{q}) <= tolerance; };
        return close(a.r, b.r) && close(a.g, b.g) && close(a.b, b.b);
    }

    bool lit(const image& frame, int x, int y) {
        return !same_rgb(at(frame, x, y), colors::black);
    }

    bool same_frames(const image& a, const image& b) {
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                const color p = at(a, x, y);
                const color q = at(b, x, y);
                if (p.r != q.r || p.g != q.g || p.b != q.b || p.a != q.a) {
                    return false;
                }
            }
        }
        return true;
    }

    // Exactly the pixels of @p box are lit.
    bool lit_box(const image& frame, const rect& box) {
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                const bool inside = x >= box.x && x < box.x + box.w && y >= box.y && y < box.y + box.h;
                if (lit(frame, x, y) != inside) {
                    return false;
                }
            }
        }
        return true;
    }

    std::string described(int x, int y, const std::string& what) {
        return "pixel " + std::to_string(x) + "," + std::to_string(y) + " " + what;
    }

    // Exactly the pixels @p expected says are lit.
    bool lit_where(const image& frame, const std::function <bool(int, int)>& expected) {
        bool ok = true;
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                if (lit(frame, x, y) != expected(x, y)) {
                    MESSAGE(described(x, y, expected(x, y) ? "should be lit" : "should not be lit"));
                    ok = false;
                }
            }
        }
        return ok;
    }

    // Every lit pixel is @p c: drawn once, wherever it is.
    bool uniform(const image& frame, const color& c) {
        bool ok = true;
        int count = 0;
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                if (lit(frame, x, y)) {
                    ++count;
                    if (!same_rgb(at(frame, x, y), c, 2)) {
                        const color p = at(frame, x, y);
                        MESSAGE(described(x, y, "is " + std::to_string(p.r) + "," + std::to_string(p.g) + ","
                                                + std::to_string(p.b)));
                        ok = false;
                    }
                }
            }
        }
        return ok && count > 0;
    }

    class snap_scope {
        public:
            explicit snap_scope(pixel_snap mode)
                : m_prev(get_pixel_snap()) {
                set_pixel_snap(mode);
            }

            ~snap_scope() { set_pixel_snap(m_prev); }

            snap_scope(const snap_scope&) = delete;
            snap_scope& operator=(const snap_scope&) = delete;

        private:
            pixel_snap m_prev;
    };

    line_params width(float w) {
        line_params p;
        p.width = w;
        return p;
    }
}

TEST_SUITE("neutrino::video::draw_lines") {
    TEST_CASE("width 1 along a row or a column covers what the one-pixel draw_line covers") {
        test::test_application app("lines width 1");
        set_draw_color(colors::red);
        const image row = drawn([] { draw_line(point{3, 5}, point{20, 5}, line_params{}); });
        CHECK(lit_box(row, rect{3, 5, 18, 1}));
        CHECK(same_rgb(at(row, 3, 5), colors::red));
        CHECK(same_frames(row, drawn([] { draw_line(point{3, 5}, point{20, 5}); })));

        const image column = drawn([] { draw_line(point{7, 25}, point{7, 2}, line_params{}); });
        CHECK(lit_box(column, rect{7, 2, 1, 24}));
        CHECK(same_frames(column, drawn([] { draw_line(point{7, 25}, point{7, 2}); })));
    }

    TEST_CASE("odd widths are crisp and grow to both sides; the ends are flat or extended") {
        test::test_application app("lines ends");
        set_draw_color(colors::white);
        line_params p = width(5.0f);

        SUBCASE("flat: at the end pixels' outer edges") {
            CHECK(lit_box(drawn([&] { draw_line(point{4, 10}, point{20, 10}, p); }), rect{4, 8, 17, 5}));
        }
        SUBCASE("extended: half the width past the end points") {
            p.ends = line_end::extended;
            CHECK(lit_box(drawn([&] { draw_line(point{4, 10}, point{20, 10}, p); }), rect{2, 8, 21, 5}));
        }
        SUBCASE("extended at width 1 is flat") {
            line_params one;
            one.ends = line_end::extended;
            CHECK(lit_box(drawn([&] { draw_line(point{4, 10}, point{20, 10}, one); }), rect{4, 10, 17, 1}));
        }
    }

    TEST_CASE("a translucent line is blended once at each corner, whatever the corners") {
        test::test_application app("lines overlap");
        set_draw_color(color{255, 0, 0, 128});
        // Every segment is long enough for the corners at its ends.
        const std::array <point, 5> points{point{4, 4}, point{26, 5}, point{27, 24}, point{14, 27}, point{3, 18}};
        for (const line_corner corners : {line_corner::sharp, line_corner::cut, line_corner::round}) {
            CAPTURE(static_cast <int>(corners));
            line_params p = width(5.0f);
            p.corners = corners;
            CHECK(uniform(drawn([&] { draw_polyline(points, p); }), color{128, 0, 0, 255}));
            CHECK(uniform(drawn([&] { draw_polyline(points, p, closed::yes); }), color{128, 0, 0, 255}));
            p.ends = line_end::round;
            CHECK(uniform(drawn([&] { draw_polyline(points, p); }), color{128, 0, 0, 255}));
            p.width = 4.0f;
            CHECK(uniform(drawn([&] { draw_polyline(points, p); }), color{128, 0, 0, 255}));
        }
        // A rectangle, and the strips of a width gradient.
        line_params p = width(5.0f);
        CHECK(uniform(drawn([&] { draw_rect(rect{6, 6, 18, 14}, p); }), color{128, 0, 0, 255}));
        p.width_gradient = {color{255, 0, 0, 128}, color{255, 0, 0, 128}, color{255, 0, 0, 128}};
        p.corners = line_corner::round;
        CHECK(uniform(drawn([&] { draw_rect(rect{6, 6, 18, 14}, p); }), color{128, 0, 0, 255}));
    }

    TEST_CASE("the length gradient runs over the whole length; with both they multiply") {
        test::test_application app("lines length gradient");
        set_draw_color(colors::green);
        line_params p;
        p.length_gradient = {colors::red, colors::blue};
        const image frame = drawn([&] { draw_line(point{0, 10}, point{31, 10}, p); });
        CHECK(at(frame, 0, 10).r > 240);
        CHECK(at(frame, 31, 10).b > 240);
        CHECK(at(frame, 16, 10).r > 100);
        CHECK(at(frame, 16, 10).b > 100);
        CHECK(at(frame, 16, 10).g == 0);

        p.width_gradient = {colors::red};
        p.length_gradient = {colors::white, colors::black};
        const image both = drawn([&] { draw_line(point{0, 10}, point{31, 10}, p); });
        CHECK(at(both, 0, 10).r > 240);
        CHECK(at(both, 31, 10).r < 15);
        CHECK(at(both, 16, 10).b == 0);

        SUBCASE("a closed line's comes back round to its first point") {
            line_params c;
            c.length_gradient = {colors::red, colors::blue};
            const image loop = drawn([&] { draw_rect(rect{4, 4, 20, 16}, c); });
            CHECK(at(loop, 5, 4).r > 240);
            CHECK(at(loop, 4, 5).b > 240);
        }
    }

    TEST_CASE("dashes are counted along the whole polyline, across its corners") {
        test::test_application app("lines dashes");
        set_draw_color(colors::white);
        set_line_style(line_style::dashed(6.0f, 4.0f));
        const std::array <point, 3> points{point{4, 4}, point{14, 4}, point{14, 20}};
        const image frame = drawn([&] { draw_polyline(points, line_params{}); });
        CHECK(lit_where(frame, [](int x, int y) {
            if (y == 4) {
                return (x >= 4 && x <= 9) || x == 14;
            }
            return x == 14 && ((y >= 5 && y <= 9) || (y >= 14 && y <= 19));
        }));
    }

    TEST_CASE("the line style's offset starts a wide line that far into its pattern") {
        test::test_application app("lines offset");
        set_draw_color(colors::white);
        // Dashes of 6 every 10 along x = 2..22, the pattern 2 in: pixels 2-5, 10-15 and 20-22.
        set_line_style(line_style::dashed(6.0f, 4.0f, 2.0f));
        const image dashes = drawn([] { draw_line(point{2, 6}, point{22, 6}, line_params{}); });
        CHECK(lit_where(dashes, [](int x, int y) {
            return y == 6 && ((x >= 2 && x <= 5) || (x >= 10 && x <= 15) || (x >= 20 && x <= 22));
        }));
        set_line_style(line_style::dashed(6.0f, 4.0f, -8.0f));                   // the same, modulo 10
        CHECK(same_frames(drawn([] { draw_line(point{2, 6}, point{22, 6}, line_params{}); }), dashes));

        // A dot every 4, 1 in: x = 5, 9, ..., 21.
        set_line_style(line_style::dotted(4.0f, 1.0f));
        const image dots = drawn([] { draw_line(point{2, 6}, point{22, 6}, line_params{}); });
        CHECK(lit_where(dots, [](int x, int y) { return y == 6 && x >= 2 && x <= 22 && (x - 2) % 4 == 3; }));

        SUBCASE("a closed line's pattern goes once round from the offset") {
            line_params c;
            set_line_style(line_style::dashed(6.0f, 4.0f));
            const image plain = drawn([&] { draw_rect(rect{4, 4, 20, 16}, c); });
            set_line_style(line_style::dashed(6.0f, 4.0f, 10.0f));             // a whole period
            CHECK(same_frames(drawn([&] { draw_rect(rect{4, 4, 20, 16}, c); }), plain));
            set_line_style(line_style::dashed(6.0f, 4.0f, 3.0f));
            const image moved = drawn([&] { draw_rect(rect{4, 4, 20, 16}, c); });
            CHECK_FALSE(same_frames(moved, plain));
            // The pattern starts 3 in at the first pixel's edge: the first dash is cut to 3
            // pixels (x = 4..6), the gap is x = 7..10, the next dash starts at x = 11.
            CHECK(lit(moved, 4, 4));
            CHECK(lit(moved, 6, 4));
            CHECK_FALSE(lit(moved, 7, 4));
            CHECK_FALSE(lit(moved, 10, 4));
            CHECK(lit(moved, 11, 4));
            // Once round: added up, no pixel is drawn twice where the pattern's end meets its
            // start, the dash it started in wrapping back over the line's end.
            const auto state = scoped_state();
            set_draw_blend_mode(blend_mode::add);
            set_draw_color(color{100, 0, 0, 255});
            CHECK(uniform(drawn([&] { draw_rect(rect{4, 4, 20, 16}, c); }), color{100, 0, 0, 255}));
        }
        set_line_style(line_style::solid());
    }

    TEST_CASE("dotted: a square as wide as the line every spacing pixels") {
        test::test_application app("lines dots");
        set_draw_color(colors::white);
        set_line_style(line_style::dotted(4.0f));
        const image one = drawn([] { draw_line(point{2, 6}, point{22, 6}, line_params{}); });
        CHECK(lit_where(one, [](int x, int y) { return y == 6 && x >= 2 && x <= 22 && (x - 2) % 4 == 0; }));

        line_params p = width(3.0f);
        set_line_style(line_style::dotted(6.0f));
        const image squares = drawn([&] { draw_line(point{2, 10}, point{26, 10}, p); });
        CHECK(lit_where(squares, [](int x, int y) {
            return y >= 9 && y <= 11 && x >= 1 && x <= 27 && (x - 1) % 6 < 3;
        }));

    }

    TEST_CASE("draw_line_thick is a line with round ends") {
        test::test_application app("lines draw_line_thick");
        set_draw_color(colors::red);
        line_params p = width(5.0f);
        p.ends = line_end::round;
        const image wide = drawn([&] { draw_line(point{4, 10}, point{20, 14}, p); });
        CHECK(same_frames(drawn([] { draw_line_thick(point{4, 10}, point{20, 14}, 5.0f); }), wide));
        set_draw_color(colors::green);
        CHECK(same_frames(drawn([] { draw_line_thick(point{4, 10}, point{20, 14}, 5.0f, colors::red); }), wide));
    }

    TEST_CASE("draw_arrow and draw_cross thicker than a pixel stroke as draw_line_thick does") {
        test::test_application app("lines thick arrow and cross");
        set_draw_color(colors::red);
        for (const float w : {2.0f, 3.0f, 4.0f}) {
            CAPTURE(w);
            // Far from the head, the shaft is the wide line itself: w rows across.
            const image arrow = drawn([&] { draw_arrow(render_pos{2, 14}, render_pos{28, 14}, 6.0f, 30.0f, w); });
            const image shaft = drawn([&] { draw_line_thick(render_pos{2, 14}, render_pos{28, 14}, w); });
            int across = 0;
            for (int y = 0; y < target_size; ++y) {
                CAPTURE(y);
                CHECK(lit(arrow, 10, y) == lit(shaft, 10, y));
                across += lit(arrow, 10, y) ? 1 : 0;
            }
            CHECK(across == static_cast <int>(w));
            // The head's sides end 6 · sin 30° = 3 rows above and below the shaft, past its width.
            CHECK(lit(arrow, 23, 11));
            CHECK(lit(arrow, 23, 17));
            CHECK_FALSE(lit(shaft, 23, 11));
            CHECK_FALSE(lit(shaft, 23, 17));
            // A cross is its two diagonals.
            const image cross = drawn([&] { draw_cross(render_pos{16, 16}, 10.0f, w); });
            const image diagonals = drawn([&] {
                draw_line_thick(render_pos{11, 11}, render_pos{21, 21}, w);
                draw_line_thick(render_pos{11, 21}, render_pos{21, 11}, w);
            });
            CHECK(same_frames(cross, diagonals));
        }
    }

    TEST_CASE("points: repeats count once, fewer than two draw nothing, a closed line has no ends") {
        test::test_application app("lines points");
        set_draw_color(colors::white);
        const line_params p = width(3.0f);
        const std::array <point, 4> repeated{point{4, 4}, point{4, 4}, point{20, 4}, point{20, 4}};
        const std::array <point, 2> plain{point{4, 4}, point{20, 4}};
        CHECK(same_frames(drawn([&] { draw_polyline(repeated, p); }), drawn([&] { draw_polyline(plain, p); })));

        const std::array <point, 3> one{point{9, 9}, point{9, 9}, point{9, 9}};
        CHECK(lit_box(drawn([&] {
            draw_polyline(one, p);
            draw_polyline(std::span <const point>{}, p);
            draw_line(point{5, 5}, point{5, 5}, p);
        }), rect{0, 0, 0, 0}));

        const std::array <point, 4> corners{point{6, 6}, point{24, 6}, point{24, 20}, point{6, 20}};
        line_params r = p;
        r.ends = line_end::round;
        CHECK(same_frames(drawn([&] { draw_polyline(corners, r, closed::yes); }),
                          drawn([&] { draw_rect(rect{6, 6, 19, 15}, p); })));
        const std::array <point, 5> back{point{6, 6}, point{24, 6}, point{24, 20}, point{6, 20}, point{6, 6}};
        CHECK(same_frames(drawn([&] { draw_polyline(back, p, closed::yes); }),
                          drawn([&] { draw_rect(rect{6, 6, 19, 15}, p); })));
    }

    TEST_CASE("draw_rect one pixel wide or high is the line along it; with no area or one pixel, nothing") {
        test::test_application app("lines thin rects");
        set_draw_color(colors::white);
        line_params p = width(3.0f);
        CHECK(same_frames(drawn([&] { draw_rect(rect{10, 4, 1, 20}, p); }),
                          drawn([&] { draw_line(point{10, 4}, point{10, 23}, p); })));
        line_params extended = p;
        extended.ends = line_end::extended;
        CHECK(same_frames(drawn([&] { draw_rect(rect{10, 4, 1, 20}, extended); }),
                          drawn([&] { draw_line(point{10, 4}, point{10, 23}, p); })));
        CHECK(same_frames(drawn([&] { draw_rect(rect{4, 10, 20, 1}, p); }),
                          drawn([&] { draw_line(point{4, 10}, point{23, 10}, p); })));
        CHECK(lit_box(drawn([&] {
            draw_rect(rect{10, 10, 1, 1}, p);
            draw_rect(rect{10, 10, 0, 5}, p);
            draw_rect(rect{10, 10, 5, -1}, p);
        }), rect{0, 0, 0, 0}));
    }

    TEST_CASE("points are rounded first under pixel_snap::logical") {
        test::test_application app("lines snap");
        set_draw_color(colors::white);
        const snap_scope snap(pixel_snap::logical);
        const line_params p = width(3.0f);
        const std::array <render_pos, 3> fractional{render_pos{4.4f, 9.6f}, render_pos{20.3f, 10.2f},
                                                    render_pos{19.6f, 24.4f}};
        const std::array <point, 3> whole{point{4, 10}, point{20, 10}, point{20, 24}};
        CHECK(same_frames(drawn([&] { draw_polyline(fractional, p); }), drawn([&] { draw_polyline(whole, p); })));
        CHECK(same_frames(drawn([&] { draw_line(render_pos{4.4f, 9.6f}, render_pos{20.3f, 10.2f}, p); }),
                          drawn([&] { draw_line(point{4, 10}, point{20, 10}, p); })));
    }

    TEST_CASE("U-turns and sharp turns on short segments draw") {
        test::test_application app("lines turns");
        set_draw_color(colors::white);
        for (const line_corner corners : {line_corner::sharp, line_corner::cut, line_corner::round}) {
            CAPTURE(static_cast <int>(corners));
            line_params p = width(5.0f);
            p.corners = corners;
            const std::array <point, 3> back{point{4, 10}, point{20, 10}, point{4, 10}};
            const image u_turn = drawn([&] { draw_polyline(back, p); });
            CHECK(lit(u_turn, 12, 10));
            CHECK_FALSE(lit(u_turn, 25, 10));
            const std::array <point, 4> zigzag{point{4, 10}, point{20, 10}, point{18, 11}, point{26, 20}};
            CHECK(lit(drawn([&] { draw_polyline(zigzag, p); }), 12, 10));
        }
    }

    TEST_CASE("the painter's blend holds for the whole line, corners and dashes included") {
        test::test_application app("lines blend");
        const color grey{100, 100, 100, 255};
        const color added{200, 100, 100, 255};
        set_draw_blend_mode(blend_mode::add);
        set_draw_color(color{100, 0, 0, 255});
        const auto check = [&](const image& frame) {
            bool ok = true;
            for (int y = 0; y < target_size; ++y) {
                for (int x = 0; x < target_size; ++x) {
                    const color c = at(frame, x, y);
                    if (!same_rgb(c, grey, 2) && !same_rgb(c, added, 2)) {
                        MESSAGE(described(x, y, "is " + std::to_string(c.r) + "," + std::to_string(c.g) + ","
                                                + std::to_string(c.b)));
                        ok = false;
                    }
                }
            }
            return ok;
        };
        const auto on_grey = [&](const std::function <void()>& draw) {
            return drawn([&] {
                const auto state = scoped_state();
                set_draw_blend_mode(blend_mode::none);
                draw_rect_fill(rect{0, 0, target_size, target_size}, grey);
                set_draw_blend_mode(blend_mode::add);
                draw();
            });
        };
        for (const float w : {1.0f, 3.0f, 5.0f}) {
            CAPTURE(w);
            const image frame = on_grey([&] { draw_rect(rect{6, 6, 18, 14}, width(w)); });
            CHECK(check(frame));
            CHECK(same_rgb(at(frame, 6, 6), added, 2));
        }
        set_line_style(line_style::dashed(12.0f, 3.0f));
        const std::array <point, 3> bend{point{6, 12}, point{6, 6}, point{29, 6}};
        const image dashed = on_grey([&] { draw_polyline(bend, width(5.0f)); });
        CHECK(check(dashed));
        CHECK(same_rgb(at(dashed, 6, 6), added, 2));
    }

    TEST_CASE("points closer than a thousandth of a pixel are one point") {
        test::test_application app("lines near points");
        set_draw_color(colors::white);
        const line_params p = width(5.0f);
        const std::array <render_pos, 3> nearly_same{render_pos{4.0f, 10.0f}, render_pos{4.0f, 10.000001f},
                                                     render_pos{20.0f, 10.0f}};
        const std::array <render_pos, 2> plain{render_pos{4.0f, 10.0f}, render_pos{20.0f, 10.0f}};
        CHECK(same_frames(drawn([&] { draw_polyline(nearly_same, p); }), drawn([&] { draw_polyline(plain, p); })));

        line_params round = p;
        round.corners = line_corner::round;
        const std::array <render_pos, 5> closing{render_pos{6.0f, 6.0f}, render_pos{24.0f, 6.0f},
                                                 render_pos{24.0f, 20.0f}, render_pos{6.0f, 20.0f},
                                                 render_pos{6.0f, 6.000004f}};
        const std::array <render_pos, 4> square{render_pos{6.0f, 6.0f}, render_pos{24.0f, 6.0f},
                                                render_pos{24.0f, 20.0f}, render_pos{6.0f, 20.0f}};
        CHECK(same_frames(drawn([&] { draw_polyline(closing, round, closed::yes); }),
                          drawn([&] { draw_polyline(square, round, closed::yes); })));
    }

    TEST_CASE("a U-turn draws its turn pixel") {
        test::test_application app("lines u-turn");
        set_draw_color(color{255, 0, 0, 128});
        const std::array <point, 3> back{point{4, 10}, point{20, 10}, point{4, 10}};
        const image frame = drawn([&] { draw_polyline(back, line_params{}); });
        CHECK(same_rgb(at(frame, 20, 10), color{128, 0, 0, 255}, 2));
        CHECK(same_rgb(at(frame, 12, 10), color{192, 0, 0, 255}, 2));
        CHECK_FALSE(lit(frame, 21, 10));
    }

    TEST_CASE("line_params and points are checked") {
        test::test_application app("lines errors");
        const point a{1, 1};
        const point b{9, 9};
        for (const float bad : {0.0f, -1.0f, std::numeric_limits <float>::quiet_NaN(),
                                std::numeric_limits <float>::infinity()}) {
            CHECK_THROWS_WITH(draw_line(a, b, width(bad)), doctest::Contains("width"));
            CHECK_THROWS_WITH(draw_rect(rect{1, 1, 5, 5}, width(bad)), doctest::Contains("width"));
            CHECK_THROWS_WITH(draw_line_thick(a, b, bad), doctest::Contains("width"));
        }
        for (const float bad : {-1.0f, 181.0f, std::numeric_limits <float>::quiet_NaN()}) {
            line_params p;
            p.cut_angle = bad;
            CHECK_THROWS_WITH(draw_line(a, b, p), doctest::Contains("cut_angle"));
        }
        line_params ends;
        ends.ends = static_cast <line_end>(7);
        CHECK_THROWS_WITH(draw_line(a, b, ends), doctest::Contains("line_end"));
        line_params corners;
        corners.corners = static_cast <line_corner>(7);
        CHECK_THROWS_WITH(draw_line(a, b, corners), doctest::Contains("line_corner"));
        const std::array <render_pos, 2> nan{render_pos{1.0f, 1.0f},
                                             render_pos{std::numeric_limits <float>::quiet_NaN(), 2.0f}};
        CHECK_THROWS_WITH(draw_polyline(nan, line_params{}), doctest::Contains("not finite"));

        SUBCASE("with no scene current it fails") {
            app.leave_scene();
            CHECK_THROWS_WITH(draw_line(a, b, line_params{}), doctest::Contains("no scene current"));
            CHECK_THROWS_WITH(draw_rect(rect{1, 1, 5, 5}, line_params{}), doctest::Contains("no scene current"));
            CHECK_THROWS_WITH(draw_polyline(std::span <const point>{}, line_params{}),
                              doctest::Contains("no scene current"));
            CHECK_THROWS_WITH(draw_line_thick(a, b, 3.0f, colors::red), doctest::Contains("no scene current"));
        }
    }
}

namespace {
    using detail::drawing::build_line;
    using detail::drawing::line_mesh;

    // The triangles of a polyline through the pixels @p points, as draw_polyline builds them.
    line_mesh mesh_of(std::span <const point> points, const line_params& p, closed shape = closed::no,
                      const line_style& style = line_style::solid()) {
        std::vector <render_pos> centres;
        for (const point& q : points) {
            centres.push_back({static_cast <float>(q.x) + 0.5f, static_cast <float>(q.y) + 0.5f});
        }
        line_mesh m;
        build_line(m, centres, shape, p, style, colors::white);
        return m;
    }

    // Triangles drawn the way a GPU draws them: a triangle covers a pixel whose centre is inside
    // it, or on an edge it owns -- of two triangles sharing an edge, exactly one owns it -- and
    // its vertex colours are interpolated there. Counts how many triangles cover each pixel.
    class raster {
        public:
            explicit raster(const line_mesh& mesh)
                : m_cells(target_size * target_size) {
                for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
                    fill(mesh.vertices[static_cast <std::size_t>(mesh.indices[i])],
                         mesh.vertices[static_cast <std::size_t>(mesh.indices[i + 1])],
                         mesh.vertices[static_cast <std::size_t>(mesh.indices[i + 2])]);
                }
            }

            [[nodiscard]] int covered(int x, int y) const { return cell(x, y).count; }
            [[nodiscard]] color colour(int x, int y) const { return cell(x, y).colour; }

            [[nodiscard]] int most() const {
                int n = 0;
                for (const auto& c : m_cells) {
                    n = std::max(n, c.count);
                }
                return n;
            }

            [[nodiscard]] int area() const {
                return static_cast <int>(std::ranges::count_if(m_cells, [](const auto& c) { return c.count > 0; }));
            }

        private:
            struct pt {
                double x;
                double y;
            };

            struct entry {
                int count{0};
                color colour{};
            };

            [[nodiscard]] const entry& cell(int x, int y) const {
                return m_cells[static_cast <std::size_t>(y * target_size + x)];
            }

            static double orient(pt a, pt b, pt p) {
                return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
            }

            // orient(a, b, p), computed from the edge's lesser end, so the two triangles sharing
            // the edge see exactly opposite values.
            static double side(pt a, pt b, pt p) {
                const bool forward = a.x < b.x || (a.x == b.x && a.y < b.y);
                return forward ? orient(a, b, p) : -orient(b, a, p);
            }

            // Whether the triangle on the positive side of a -> b owns the edge: true one way
            // round, false the other. The top-left rule: the triangles are clockwise on screen
            // (y down), so a top edge runs right and a left edge runs up.
            static bool owns(pt a, pt b) {
                return b.y < a.y || (b.y == a.y && b.x > a.x);
            }

            void fill(const sdlpp::vertex& v0, const sdlpp::vertex& v1, const sdlpp::vertex& v2) {
                pt a{v0.position.x, v0.position.y};
                pt b{v1.position.x, v1.position.y};
                pt c{v2.position.x, v2.position.y};
                const sdlpp::vertex* va = &v0;
                const sdlpp::vertex* vb = &v1;
                const sdlpp::vertex* vc = &v2;
                double whole = orient(a, b, c);
                if (whole == 0.0) {
                    return;
                }
                if (whole < 0.0) {
                    std::swap(b, c);
                    std::swap(vb, vc);
                    whole = -whole;
                }
                const auto inside = [](double w, pt from, pt to) { return w > 0.0 || (w == 0.0 && owns(from, to)); };
                const auto mixed = [&](float ca, float cb, float cc, double wa, double wb, double wc) {
                    const double v = (wa * ca + wb * cb + wc * cc) / whole;
                    return static_cast <std::uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255.0));
                };
                for (int y = 0; y < target_size; ++y) {
                    for (int x = 0; x < target_size; ++x) {
                        const pt p{x + 0.5, y + 0.5};
                        const double wa = side(b, c, p);
                        const double wb = side(c, a, p);
                        const double wc = side(a, b, p);
                        if (!inside(wa, b, c) || !inside(wb, c, a) || !inside(wc, a, b)) {
                            continue;
                        }
                        entry& e = m_cells[static_cast <std::size_t>(y * target_size + x)];
                        ++e.count;
                        e.colour = color{mixed(va->color.r, vb->color.r, vc->color.r, wa, wb, wc),
                                         mixed(va->color.g, vb->color.g, vc->color.g, wa, wb, wc),
                                         mixed(va->color.b, vb->color.b, vc->color.b, wa, wb, wc),
                                         mixed(va->color.a, vb->color.a, vc->color.a, wa, wb, wc)};
                    }
                }
            }

            std::vector <entry> m_cells;
    };

    // No pixel is covered twice, and some are covered.
    bool once(const line_mesh& mesh) {
        const raster r(mesh);
        if (r.most() > 1) {
            for (int y = 0; y < target_size; ++y) {
                for (int x = 0; x < target_size; ++x) {
                    if (r.covered(x, y) > 1) {
                        MESSAGE(described(x, y, "is covered " + std::to_string(r.covered(x, y)) + " times"));
                    }
                }
            }
            return false;
        }
        return r.area() > 0;
    }

    bool on_border(const rect& r, int x, int y) {
        const bool in = x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
        const bool interior = x > r.x && x < r.x + r.w - 1 && y > r.y && y < r.y + r.h - 1;
        return in && !interior;
    }
}

TEST_SUITE("neutrino::video::line_mesh") {
    TEST_CASE("the pieces of a line never cover a pixel twice, whatever its corners and ends") {
        // Every segment is long enough for the corners at its ends.
        const std::array <point, 5> points{point{4, 4}, point{26, 5}, point{27, 24}, point{14, 27}, point{3, 18}};
        for (const line_corner corners : {line_corner::sharp, line_corner::cut, line_corner::round}) {
            for (const line_end ends : {line_end::flat, line_end::extended, line_end::round}) {
                for (const float w : {1.0f, 4.0f, 5.0f}) {
                    CAPTURE(static_cast <int>(corners));
                    CAPTURE(static_cast <int>(ends));
                    CAPTURE(w);
                    line_params p = width(w);
                    p.corners = corners;
                    p.ends = ends;
                    CHECK(once(mesh_of(points, p)));
                    CHECK(once(mesh_of(points, p, closed::yes)));
                    p.width_gradient = {colors::red, colors::green, colors::blue};
                    p.length_gradient = {colors::white, colors::red, colors::white};
                    CHECK(once(mesh_of(points, p)));
                    CHECK(once(mesh_of(points, p, closed::yes)));
                    // The corner is well inside a dash: 4.5 pixels from its start, 5.5 from its end.
                    const std::array <point, 3> bend{point{4, 4}, point{24, 4}, point{24, 24}};
                    CHECK(once(mesh_of(bend, p, closed::no, line_style::dashed(10.0f, 6.0f))));
                }
            }
        }
    }

    TEST_CASE("draw_rect with width 3 and three colours across is three one-pixel rectangles") {
        const color outer{200, 40, 40, 255};
        const color middle{40, 200, 40, 255};
        const color inner{40, 40, 200, 255};
        line_params p = width(3.0f);
        p.width_gradient = {outer, outer, middle, middle, inner, inner};
        const std::array <point, 4> border{point{8, 8}, point{19, 8}, point{19, 17}, point{8, 17}};
        const raster r(mesh_of(border, p, closed::yes));
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                if (on_border(rect{7, 7, 14, 12}, x, y)) {
                    CHECK(r.covered(x, y) == 1);
                    CHECK(same_rgb(r.colour(x, y), outer, 1));
                } else if (on_border(rect{8, 8, 12, 10}, x, y)) {
                    CHECK(r.covered(x, y) == 1);
                    CHECK(same_rgb(r.colour(x, y), middle, 1));
                } else if (on_border(rect{9, 9, 10, 8}, x, y)) {
                    CHECK(r.covered(x, y) == 1);
                    CHECK(same_rgb(r.colour(x, y), inner, 1));
                } else {
                    CHECK(r.covered(x, y) == 0);
                }
            }
        }
    }

    TEST_CASE("round ends are half discs round the end points, each half in its own side's colours") {
        line_params p = width(5.0f);
        p.ends = line_end::round;
        const std::array <point, 2> line{point{4, 10}, point{20, 10}};
        const raster r(mesh_of(line, p));
        CHECK(r.covered(2, 10) == 1);
        CHECK(r.covered(22, 10) == 1);
        CHECK(r.covered(3, 9) == 1);
        CHECK(r.covered(1, 10) == 0);
        CHECK(r.covered(23, 10) == 0);
        CHECK(r.covered(2, 8) == 0);
        CHECK(r.covered(2, 12) == 0);
        CHECK(r.covered(22, 12) == 0);

        p.width = 7.0f;
        p.width_gradient = {colors::red, colors::red, colors::blue, colors::blue};
        const std::array <point, 2> wide{point{4, 10}, point{27, 10}};
        const raster halves(mesh_of(wide, p));
        CHECK(same_rgb(halves.colour(2, 9), colors::red, 1));
        CHECK(same_rgb(halves.colour(2, 11), colors::blue, 1));
        CHECK(same_rgb(halves.colour(29, 9), colors::red, 1));
        CHECK(same_rgb(halves.colour(29, 11), colors::blue, 1));
    }

    TEST_CASE("corners: sharp meets in a point, cut is cut off flat, round is rounded") {
        const std::array <point, 3> points{point{6, 6}, point{20, 6}, point{20, 24}};
        line_params p = width(7.0f);
        const raster sharp(mesh_of(points, p));
        p.corners = line_corner::cut;
        const raster cut(mesh_of(points, p));
        p.corners = line_corner::round;
        const raster round(mesh_of(points, p));

        CHECK(sharp.covered(23, 3) == 1);
        CHECK(round.covered(23, 3) == 0);
        CHECK(cut.covered(23, 3) == 0);
        CHECK(sharp.covered(22, 4) == 1);
        CHECK(round.covered(22, 4) == 1);
        CHECK(cut.covered(22, 4) == 0);
        CHECK(cut.covered(21, 5) == 1);
        // The inner side is the same: the edges meet at (17, 10).
        for (const raster* r : {&sharp, &cut, &round}) {
            CHECK(r->covered(17, 9) == 1);
            CHECK(r->covered(16, 10) == 0);
        }
    }

    TEST_CASE("a sharp corner narrower than cut_angle is cut") {
        // The corner at (16, 10) is 28 degrees.
        const std::array <point, 3> points{point{0, 6}, point{16, 10}, point{0, 14}};
        line_params p = width(3.0f);
        CHECK(raster(mesh_of(points, p)).covered(20, 10) == 0);
        p.cut_angle = 0.0f;
        CHECK(raster(mesh_of(points, p)).covered(20, 10) == 1);
        p.cut_angle = 27.0f;
        CHECK(raster(mesh_of(points, p)).covered(20, 10) == 1);
    }

    TEST_CASE("the width gradient runs from the left edge to the right edge, walking first to last") {
        line_params p = width(3.0f);
        p.width_gradient = {colors::red, colors::red, colors::green, colors::green, colors::blue, colors::blue};
        const std::array <point, 2> rightwards{point{4, 10}, point{27, 10}};
        const raster right(mesh_of(rightwards, p));
        CHECK(same_rgb(right.colour(12, 9), colors::red, 1));
        CHECK(same_rgb(right.colour(12, 10), colors::green, 1));
        CHECK(same_rgb(right.colour(12, 11), colors::blue, 1));
        const std::array <point, 2> leftwards{point{27, 10}, point{4, 10}};
        const raster left(mesh_of(leftwards, p));
        CHECK(same_rgb(left.colour(12, 9), colors::blue, 1));
        CHECK(same_rgb(left.colour(12, 11), colors::red, 1));
    }

    TEST_CASE("dotted with round ends: discs as wide as the line") {
        line_params p = width(7.0f);
        p.ends = line_end::round;
        const std::array <point, 2> line{point{4, 10}, point{20, 10}};
        const raster r(mesh_of(line, p, closed::no, line_style::dotted(8.0f)));
        CHECK(r.covered(4, 10) == 1);
        CHECK(r.covered(4, 7) == 1);
        CHECK(r.covered(1, 7) == 0);
        CHECK(r.covered(12, 13) == 1);
        CHECK(r.covered(20, 13) == 1);
        CHECK(r.covered(8, 7) == 0);
        CHECK(r.most() == 1);
    }

    TEST_CASE("a dash ending just past a corner overlaps the corner's inner side, and only there") {
        // The corner at (24, 4) is 1.5 pixels into the dash's last pixel run: shorter than the
        // corner's inner sides need, so they overlap; nothing is drawn past the dash's end.
        const std::array <point, 3> bend{point{4, 4}, point{24, 4}, point{24, 24}};
        line_params p = width(5.0f);
        const raster r(mesh_of(bend, p, closed::no, line_style::dashed(22.0f, 6.0f)));
        CHECK(r.most() == 2);
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                if (r.covered(x, y) == 2) {
                    CHECK(x >= 22);
                    CHECK(x <= 24);
                    CHECK(y >= 4);
                    CHECK(y <= 6);
                }
            }
        }
        CHECK(r.covered(23, 6) == 1);
        CHECK(r.covered(24, 7) == 0);
        CHECK(r.covered(26, 4) == 1);
    }

    TEST_CASE("a segment with an end lends its corner all its length, whatever the ends") {
        // The last segment is 4 pixels; the right angle needs 3.5 of it at width 7.
        const std::array <point, 3> bend{point{4, 4}, point{20, 4}, point{20, 8}};
        for (const line_end ends : {line_end::flat, line_end::extended, line_end::round}) {
            CAPTURE(static_cast <int>(ends));
            line_params p = width(7.0f);
            p.ends = ends;
            CHECK(once(mesh_of(bend, p)));
            p.corners = line_corner::round;
            CHECK(once(mesh_of(bend, p)));
        }
    }

    TEST_CASE("no two triangles in a row share two corners") {
        const std::array <point, 5> points{point{4, 4}, point{26, 5}, point{27, 24}, point{14, 27}, point{3, 18}};
        const std::array <point, 4> border{point{6, 6}, point{23, 6}, point{23, 19}, point{6, 19}};
        for (const line_corner corners : {line_corner::sharp, line_corner::cut, line_corner::round}) {
            for (const line_end ends : {line_end::flat, line_end::extended, line_end::round}) {
                line_params p = width(5.0f);
                p.corners = corners;
                p.ends = ends;
                for (const line_mesh& m : {mesh_of(points, p), mesh_of(points, p, closed::yes),
                                           mesh_of(border, p, closed::yes),
                                           mesh_of(points, p, closed::no, line_style::dashed(12.0f, 3.0f)),
                                           mesh_of(points, p, closed::no, line_style::dotted(7.0f))}) {
                    REQUIRE(m.indices.size() % 3 == 0);
                    int shared_two = 0;
                    for (std::size_t i = 3; i < m.indices.size(); i += 3) {
                        int shared = 0;
                        for (std::size_t a = i; a < i + 3; ++a) {
                            for (std::size_t b = i - 3; b < i; ++b) {
                                shared += m.indices[a] == m.indices[b] ? 1 : 0;
                            }
                        }
                        shared_two += shared >= 2 ? 1 : 0;
                    }
                    CAPTURE(static_cast <int>(corners));
                    CAPTURE(static_cast <int>(ends));
                    CHECK(shared_two == 0);
                }
            }
        }
    }

    TEST_CASE("round shapes keep their area however narrow the line") {
        line_params p = width(0.5f);
        p.ends = line_end::round;
        const std::array <point, 2> line{point{2, 6}, point{22, 6}};
        const raster dots(mesh_of(line, p, closed::no, line_style::dotted(4.0f)));
        for (int x = 2; x <= 22; x += 4) {
            CAPTURE(x);
            CHECK(dots.covered(x, 6) == 1);
        }
        p.corners = line_corner::round;
        const std::array <point, 3> back{point{4, 10}, point{20, 10}, point{4, 10}};
        CHECK(raster(mesh_of(back, p)).covered(20, 10) >= 1);
    }

    TEST_CASE("a U-turn is cut at the turn pixel's outer edge") {
        const std::array <point, 3> back{point{4, 10}, point{20, 10}, point{4, 10}};
        for (const float w : {1.0f, 5.0f}) {
            CAPTURE(w);
            const raster r(mesh_of(back, width(w)));
            CHECK(r.covered(20, 10) == 1);
            CHECK(r.covered(12, 10) == 2);
            CHECK(r.covered(21, 10) == 0);
            const std::array <point, 2> two{point{4, 10}, point{20, 10}};
            // Closed, the line runs over itself: both turn pixels are drawn.
            const raster loop(mesh_of(two, width(w), closed::yes));
            CHECK(loop.covered(20, 10) >= 1);
            CHECK(loop.covered(4, 10) >= 1);
            CHECK(loop.covered(3, 10) == 0);
            CHECK(loop.covered(21, 10) == 0);
        }
    }
}

namespace {
    // The corners of a 16 x 20 L, as fill_polygon takes them: its pixels are those whose centres
    // lie inside.
    const std::array <render_pos, 6> l_shape{render_pos{4, 4}, render_pos{20, 4}, render_pos{20, 10},
                                             render_pos{10, 10}, render_pos{10, 24}, render_pos{4, 24}};

    bool in_l_shape(int x, int y) {
        return (x >= 4 && x < 20 && y >= 4 && y < 10) || (x >= 4 && x < 10 && y >= 4 && y < 24);
    }

    template<std::size_t N>
    std::array <render_pos, N> reversed(std::array <render_pos, N> points) {
        std::reverse(points.begin(), points.end());
        return points;
    }
}

TEST_SUITE("neutrino::video::fill_polygon") {
    TEST_CASE("a rectangle's corners fill what draw_rect_fill fills, either winding, either form") {
        test::test_application app("fill rect");
        set_draw_color(colors::white);
        const image expected = drawn([] { draw_rect_fill(rect{2, 3, 10, 7}); });
        const std::array <render_pos, 4> corners{render_pos{2, 3}, render_pos{12, 3}, render_pos{12, 10},
                                                 render_pos{2, 10}};
        CHECK(same_frames(drawn([&] { fill_polygon(corners); }), expected));
        CHECK(same_frames(drawn([&] { fill_polygon(reversed(corners)); }), expected));
        const std::array <point, 4> pixels{point{2, 3}, point{12, 3}, point{12, 10}, point{2, 10}};
        CHECK(same_frames(drawn([&] { fill_polygon(pixels); }), expected));
        CHECK(same_frames(drawn([&] { fill_polygon(pixels, colors::white); }), expected));
    }

    TEST_CASE("a concave polygon fills the pixels whose centres are inside") {
        test::test_application app("fill concave");
        const image frame = drawn([] { fill_polygon(l_shape, colors::white); });
        CHECK(lit_where(frame, in_l_shape));
        CHECK(lit_where(drawn([] { fill_polygon(reversed(l_shape), colors::white); }), in_l_shape));
    }

    TEST_CASE("a translucent fill is blended once, fan and ear clipping alike") {
        test::test_application app("fill once");
        set_draw_color(color{255, 0, 0, 128});
        const color once{128, 0, 0, 255};
        const std::array <render_pos, 4> square{render_pos{3, 3}, render_pos{25, 3}, render_pos{25, 20},
                                                render_pos{3, 20}};
        CHECK(uniform(drawn([&] { fill_polygon(square); }), once));
        CHECK(uniform(drawn([] { fill_polygon(l_shape); }), once));
        const std::vector <render_pos> oval = ellipse(render_pos{16, 16}, 12, 9);
        CHECK(uniform(drawn([&] { fill_polygon(oval); }), once));
        const std::vector <render_pos> star{{16, 2}, {19, 12}, {30, 12}, {21, 18}, {25, 29},
                                            {16, 22}, {7, 29}, {11, 18}, {2, 12}, {13, 12}};
        CHECK(uniform(drawn([&] { fill_polygon(star); }), once));
    }

    TEST_CASE("the painter's blend holds for a filled rectangle") {
        test::test_application app("fill blend");
        const color grey{100, 100, 100, 255};
        const color added{200, 100, 100, 255};
        const std::array <render_pos, 4> square{render_pos{6, 6}, render_pos{24, 6}, render_pos{24, 20},
                                                render_pos{6, 20}};
        const image frame = drawn([&] {
            const auto state = scoped_state();
            set_draw_blend_mode(blend_mode::none);
            draw_rect_fill(rect{0, 0, target_size, target_size}, grey);
            set_draw_blend_mode(blend_mode::add);
            fill_polygon(square, color{100, 0, 0, 255});
        });
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                const bool inside = x >= 6 && x < 24 && y >= 6 && y < 20;
                CAPTURE(x);
                CAPTURE(y);
                CHECK(same_rgb(at(frame, x, y), inside ? added : grey, 2));
            }
        }
    }

    TEST_CASE("under pixel_snap::logical the corners drawn are rounded") {
        test::test_application app("fill snap");
        const snap_scope snap(pixel_snap::logical);
        const std::array <render_pos, 4> off_grid{render_pos{2.4f, 3.4f}, render_pos{11.6f, 2.6f},
                                                  render_pos{12.4f, 9.6f}, render_pos{1.6f, 10.4f}};
        CHECK(lit_box(drawn([&] { fill_polygon(off_grid, colors::white); }), rect{2, 3, 10, 7}));
    }

    TEST_CASE("under pixel_snap::logical a thin polygon is checked as given, not as rounded") {
        // Rounded to whole pixels, the top and bottom of a thin ellipse fall on the same row and
        // the polygon would touch itself; as given it is simple, and fills.
        test::test_application app("fill snap thin");
        const snap_scope snap(pixel_snap::logical);
        int filled = 0;
        for (const float rx : {3.0f, 5.0f, 10.0f, 14.0f}) {
            for (const float ry : {0.3f, 0.6f, 1.0f, 1.5f, 2.0f}) {
                for (const float cx : {16.0f, 16.25f, 16.5f, 16.7f}) {
                    for (const float cy : {16.0f, 16.3f, 16.5f, 16.8f}) {
                        CAPTURE(rx);
                        CAPTURE(ry);
                        CAPTURE(cx);
                        CAPTURE(cy);
                        const std::vector <render_pos> oval = ellipse(render_pos{cx, cy}, rx, ry);
                        CHECK_NOTHROW((void) drawn([&] { fill_polygon(oval, colors::white); }));
                        ++filled;
                    }
                }
            }
        }
        CHECK(filled == 320);
    }

    TEST_CASE("few points, points on one line and repeated points") {
        test::test_application app("fill points");
        const image nothing = drawn([] {});
        CHECK(same_frames(drawn([] { fill_polygon(std::span <const render_pos>{}, colors::white); }), nothing));
        const std::array <render_pos, 2> two{render_pos{2, 2}, render_pos{20, 20}};
        CHECK(same_frames(drawn([&] { fill_polygon(two, colors::white); }), nothing));
        const std::array <render_pos, 4> line{render_pos{2, 2}, render_pos{10, 10}, render_pos{20, 20},
                                              render_pos{5, 5}};
        CHECK(same_frames(drawn([&] { fill_polygon(line, colors::white); }), nothing));

        // Repeats in a row, and the first point again at the end, count once.
        const std::array <render_pos, 9> repeated{l_shape[0], l_shape[0], l_shape[1], l_shape[2], l_shape[2],
                                                  l_shape[3], l_shape[4], l_shape[5], l_shape[0]};
        CHECK(lit_where(drawn([&] { fill_polygon(repeated, colors::white); }), in_l_shape));
    }

    TEST_CASE("fill_polygon is checked") {
        test::test_application app("fill checks");
        // Crossing, a corner on another edge, two corners meeting.
        const std::array <render_pos, 4> bowtie{render_pos{2, 2}, render_pos{20, 20}, render_pos{20, 2},
                                                render_pos{2, 20}};
        const std::array <render_pos, 7> touching{render_pos{0, 0}, render_pos{16, 0}, render_pos{16, 16},
                                                  render_pos{10, 16}, render_pos{8, 0}, render_pos{6, 16},
                                                  render_pos{0, 16}};
        const std::array <render_pos, 6> eight{render_pos{0, 0}, render_pos{8, 8}, render_pos{16, 0},
                                               render_pos{16, 16}, render_pos{8, 8}, render_pos{0, 16}};
        CHECK_THROWS_WITH(fill_polygon(bowtie), doctest::Contains("not simple"));
        CHECK_THROWS_WITH(fill_polygon(touching), doctest::Contains("not simple"));
        CHECK_THROWS_WITH(fill_polygon(eight), doctest::Contains("not simple"));
        const std::array <render_pos, 3> nan{render_pos{1, 1}, render_pos{std::numeric_limits <float>::quiet_NaN(), 2},
                                             render_pos{5, 9}};
        CHECK_THROWS_WITH(fill_polygon(nan), doctest::Contains("not finite"));

        SUBCASE("with no scene current it fails") {
            app.leave_scene();
            CHECK_THROWS_WITH(fill_polygon(l_shape), doctest::Contains("no scene current"));
        }
    }
}

