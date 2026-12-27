//
// Created by igor on 27/12/2026.
//
// WITH_TARGET(canvas): the painter's calls drawn on a canvas, on the CPU.

#include <doctest/doctest.h>

#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/canvas.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/image/palette_builder.hh>
#include <neutrino/video/painter/camera.hh>
#include <neutrino/video/painter/draw_geometry.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/painter/draw_mesh.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/painter/layer_ops.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"
#include "video/canvas/canvas_core.hh"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    // A temporary canvas is not bound: what is drawn on it would be gone before it was shown.
    template <typename C>
    concept binds_temporaries = requires { C::create(dim{1, 1}).bind(); };
    static_assert(!binds_temporaries <indexed_canvas> && !binds_temporaries <rgba_canvas>);
    static_assert(!std::is_copy_constructible_v <canvas_target_scope>);
    static_assert(std::is_nothrow_move_constructible_v <canvas_target_scope>);

    constexpr int w = 48;
    constexpr int h = 40;

    [[nodiscard]] texture make_target(int width, int height) {
        auto t = texture::create(dim{width, height}, texture_access::target);
        REQUIRE(t.has_value());
        return std::move(*t);
    }

    [[nodiscard]] color pixel_at(const image& img, int x, int y) {
        const auto c = img.get_pixel(x, y);
        REQUIRE(c.has_value());
        return *c;
    }

    [[nodiscard]] bool near(const color& a, const color& b, int by) {
        return std::abs(a.r - b.r) <= by && std::abs(a.g - b.g) <= by && std::abs(a.b - b.b) <= by
               && std::abs(a.a - b.a) <= by;
    }

    template <image_kind K>
    [[nodiscard]] std::uint64_t uploads(const canvas <K>& c) {
        return detail::canvas_access::core(c).upload_count();
    }

    // Where the painter's calls make a texture and an RGBA canvas of the same size differ.
    struct comparison {
        std::vector <point> differ;
        // The rows, for a failure's message: '.' the same, 'T' drawn on the texture only, 'C'
        // on the canvas only, 'x' drawn on both in other colours.
        std::string picture;
    };

    // Runs @p draw on a texture and on an RGBA canvas, both opaque black first, and compares
    // them: pixels apart by more than @p by in a channel differ.
    [[nodiscard]] comparison compared(texture& target, const std::function <void()>& draw, int by = 0) {
        WITH_TARGET(target, colors::black) {
            draw();
        }
        rgba_canvas c = rgba_canvas::create(dim{w, h});
        WITH_TARGET(c, colors::black) {
            draw();
        }
        const image painted = target.to_image();
        comparison out;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const color on_texture = pixel_at(painted, x, y);
                const color on_canvas = c.get_pixel(x, y);
                const bool same = near(on_texture, on_canvas, by);
                if (!same) {
                    out.differ.push_back({x, y});
                }
                const bool texture_drawn = on_texture != colors::black;
                const bool canvas_drawn = on_canvas != colors::black;
                out.picture += same ? '.' : texture_drawn && canvas_drawn ? 'x' : texture_drawn ? 'T' : 'C';
            }
            out.picture += '\n';
        }
        if (out.differ.empty()) {
            out.picture.clear();
        }
        return out;
    }

    // Black, red, green, blue, white: entries 0-4; black past them.
    [[nodiscard]] palette five() {
        palette_builder b(5);
        b.set(0, colors::black);
        b.set(1, colors::red);
        b.set(2, colors::green);
        b.set(3, colors::blue);
        b.set(4, colors::white);
        return std::move(b).build();
    }

    // Pixel snapping set while alive, the mode before put back after.
    class snap_scope {
        public:
            explicit snap_scope(pixel_snap mode)
                : m_before(get_pixel_snap()) {
                set_pixel_snap(mode);
            }

            ~snap_scope() { set_pixel_snap(m_before); }

            snap_scope(const snap_scope&) = delete;
            snap_scope& operator=(const snap_scope&) = delete;

        private:
            pixel_snap m_before;
    };

    struct shape {
        std::string name;
        std::function <void()> draw;
    };
}

TEST_SUITE("canvas") {
    // The software renderer, the one the tests run on, takes whole pixels for points, lines and
    // rectangles, and cuts a fractional vertex of a triangle down to a whole pixel: the shapes
    // here keep to what it draws as a GPU does. Fractional areas, round ends and corners match
    // too, checked on the GL renderers.
    TEST_CASE("inside WITH_TARGET(canvas) the painter's shapes draw the pixels they draw on a texture") {
        test::test_application app("canvas target parity");
        texture target = make_target(w, h);
        const std::vector <shape> shapes{
            {"points", [] {
                draw_point(point{3, 4}, colors::red);
                draw_point(point{47, 39}, colors::green);
                draw_point(point{-1, 2}, colors::red);
            }},
            {"lines", [] {
                draw_line(point{2, 3}, point{40, 9}, colors::red);
                draw_line(point{5, 35}, point{9, 2}, colors::green);
                draw_line(point{0, 0}, point{47, 39}, colors::blue);
                draw_line(point{40, 5}, point{3, 30}, colors::white);
                draw_line(point{2, 12}, point{30, 12}, colors::red);
                draw_line(point{44, 1}, point{44, 38}, colors::green);
            }},
            {"rectangles", [] {
                draw_rect(rect{3, 4, 20, 10}, colors::red);
                draw_rect_fill(rect{5, 6, 7, 8}, colors::green);
                draw_rect_fill(rect{-5, -5, 10, 10}, colors::blue);
                draw_rect(30, 30, 40, 38, colors::white);
                draw_rect_fill(render_rect{40.0f, 2.0f, 3.0f, 30.0f}, colors::red);
            }},
            {"circles", [] {
                draw_circle(20, 18, 9, colors::red);
                draw_circle_fill(30, 25, 12, colors::green);
                draw_circle(5, 5, 0, colors::blue);
                draw_circle_fill(44, 4, 0, colors::red);
                draw_circle_fill(-3, 20, 8, colors::white);
            }},
            {"triangles", [] {
                draw_triangle(point{2, 2}, point{40, 8}, point{10, 35}, colors::red);
                draw_triangle_fill(point{30, 3}, point{46, 30}, point{20, 38}, colors::green);
                draw_triangle_fill(render_pos{3.4f, 20.6f}, render_pos{18.2f, 24.0f}, render_pos{6.0f, 38.7f},
                                   colors::blue);
                draw_triangle_fill(point{-10, -10}, point{60, 4}, point{4, 60}, color{255, 255, 0, 255});
            }},
            {"wide lines", [] {
                // Odd widths through pixel centres, square ends and corners: whole-pixel corners.
                WITH_STATE() {
                    line_params p;
                    p.width = 3.0f;
                    p.ends = line_end::extended;
                    set_draw_color(colors::red);
                    draw_line(point{4, 30}, point{40, 30}, p);
                    set_draw_color(colors::green);
                    draw_line(point{44, 2}, point{44, 36}, p);
                    set_draw_color(colors::blue);
                    draw_rect(rect{8, 10, 30, 12}, p);
                    const std::array <point, 4> through{point{2, 2}, point{20, 2}, point{20, 8}, point{36, 8}};
                    set_draw_color(colors::white);
                    draw_polyline(through, p);
                    set_line_style(line_style::dashed(6.0f, 3.0f));
                    draw_line(point{2, 36}, point{40, 36}, p);
                }
            }},
            {"fill_polygon", [] {
                const std::array <point, 5> star{point{2, 2}, point{30, 2}, point{30, 20}, point{16, 8}, point{2, 20}};
                fill_polygon(star, colors::red);
                const std::array <render_pos, 3> tri{render_pos{1.0f, 22.0f}, render_pos{41.0f, 25.0f},
                                                     render_pos{12.0f, 39.0f}};
                fill_polygon(tri, colors::green);
            }},
            {"world space", [] {
                WITH_STATE() {
                    set_camera(camera{.target = world_pos{10.0f, 8.0f}, .zoom = 2.0f});
                    draw_point(world_pos{3.0f, 4.0f}, colors::red);
                    draw_rect(world_bounds{world_pos{2.0f, 2.0f}, world_pos{9.0f, 7.0f}}, colors::blue);
                    draw_rect_fill(world_bounds{world_pos{12.0f, 2.0f}, world_pos{19.0f, 6.0f}}, colors::white);
                    draw_triangle_fill(world_pos{12.0f, 8.0f}, world_pos{20.0f, 14.0f}, world_pos{14.0f, 19.0f},
                                       colors::red);
                    // Past zoom 1 a world circle is a ring of fractional corners.
                    set_camera(camera{.target = world_pos{24.0f, 20.0f}});
                    draw_circle(world_pos{10.0f, 30.0f}, 6.0f, colors::green);
                    draw_circle_fill(world_pos{36.0f, 30.0f}, 5.0f, colors::blue);
                }
            }},
        };
        for (const shape& s : shapes) {
            const comparison found = compared(target, s.draw);
            INFO(s.name, "\n", found.picture);
            CHECK(found.differ.size() == 0);
        }

        // Blended: the same pixels, mixed as the GPU mixes them, to a rounding.
        const comparison blended = compared(target, [] {
            draw_rect_fill(rect{2, 2, 20, 20}, color{255, 0, 0, 128});
            draw_circle_fill(20, 20, 10, color{0, 255, 0, 100});
            const std::array <point, 3> tri{point{30, 2}, point{46, 30}, point{20, 30}};
            fill_polygon(tri, color{255, 255, 255, 60});
        }, 2);
        INFO(blended.picture);
        CHECK(blended.differ.size() == 0);

        // An outline is the border of the fill, each pixel once: an empty rectangle draws
        // nothing, a negative one the border of what its fill covers, a thin translucent one
        // blends each pixel once.
        const comparison outlines = compared(target, [] {
            draw_rect(rect{3, 3, 0, 5}, colors::red);
            draw_rect(3, 20, 3, 28, colors::red);
            draw_rect(rect{20, 2, -4, 5}, colors::green);
            draw_rect(render_rect{30.25f, 2.0f, 0.5f, 5.0f}, colors::white);
            draw_rect(render_rect{40.0f, 2.0f, 5.0f, 0.4f}, colors::white);
            draw_rect(rect{3, 33, 8, 1}, color{255, 0, 0, 128});
            draw_rect(rect{20, 30, 1, 8}, color{0, 255, 0, 128});
            draw_rect(rect{30, 30, 2, 2}, color{0, 0, 255, 128});
        });
        INFO(outlines.picture);
        CHECK(outlines.differ.size() == 0);
        const image drawn = target.to_image();     // the texture keeps what compared() drew
        for (const point& in_empty : {point{3, 3}, point{2, 3}, point{3, 5}, point{3, 20}, point{3, 24}}) {
            CHECK(pixel_at(drawn, in_empty.x, in_empty.y) == colors::black);
        }
        CHECK(pixel_at(drawn, 16, 2) == colors::green);
        CHECK(pixel_at(drawn, 19, 6) == colors::green);
        CHECK(pixel_at(drawn, 15, 2) == colors::black);
        CHECK(pixel_at(drawn, 20, 2) == colors::black);
        CHECK(pixel_at(drawn, 30, 2) == colors::white);
        CHECK(pixel_at(drawn, 31, 2) == colors::black);
        CHECK(pixel_at(drawn, 42, 2) == colors::black);
        CHECK(pixel_at(drawn, 3, 33) == pixel_at(drawn, 6, 33));
        CHECK(near(pixel_at(drawn, 3, 33), color{128, 0, 0, 255}, 2));
        CHECK(near(pixel_at(drawn, 20, 30), color{0, 128, 0, 255}, 2));
        CHECK(pixel_at(drawn, 20, 30) == pixel_at(drawn, 20, 34));
        CHECK(near(pixel_at(drawn, 30, 30), color{0, 0, 128, 255}, 2));
        CHECK(pixel_at(drawn, 30, 30) == pixel_at(drawn, 31, 31));

        // A line of no length is its pixel, as on the GL renderers; the software one draws none.
        rgba_canvas dot = rgba_canvas::create(dim{w, h});
        WITH_TARGET(dot) {
            draw_line(point{7, 7}, point{7, 7}, colors::white);
        }
        CHECK(dot.get_pixel(7, 7) == colors::white);
        CHECK(dot.get_pixel(6, 7) == colors::black);
        CHECK(dot.get_pixel(8, 7) == colors::black);
    }

    // Dashes, dots, arrow heads and anti-aliasing are sdlpp's CPU forms of them, as the canvas's
    // members draw them; a GPU's may put a pixel elsewhere.
    TEST_CASE("inside WITH_TARGET(canvas) the painter's one-pixel lines draw as the canvas's members draw them") {
        test::test_application app("canvas target members");
        const auto same = [](const rgba_canvas& a, const rgba_canvas& b) {
            int differ = 0;
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    differ += a.get_pixel(x, y) == b.get_pixel(x, y) ? 0 : 1;
                }
            }
            return differ;
        };
        rgba_canvas by_painter = rgba_canvas::create(dim{w, h});
        rgba_canvas by_members = rgba_canvas::create(dim{w, h});
        WITH_TARGET(by_painter) {
            draw_line_dashed(point{2, 3}, point{44, 30}, 4, 3, colors::red);
            draw_line_dotted(point{2, 30}, point{44, 3}, 3, colors::green);
            draw_line_aa(point{1, 38}, point{46, 20}, colors::white);
            draw_arrow(point{5, 5}, point{40, 30}, 8, 30.0f, colors::red);
            draw_cross(point{20, 20}, 9, colors::green);
            draw_line(point{-10, 5}, point{60, 30}, colors::blue);
        }
        by_members.draw_line_dashed(point{2, 3}, point{44, 30}, 4, 3, colors::red);
        by_members.draw_line_dotted(point{2, 30}, point{44, 3}, 3, colors::green);
        by_members.draw_line_aa(point{1, 38}, point{46, 20}, colors::white);
        by_members.draw_arrow(point{5, 5}, point{40, 30}, 8, 30.0f, 1.0f, colors::red);
        by_members.draw_cross(point{20, 20}, 9, 1.0f, colors::green);
        by_members.draw_line(point{-10, 5}, point{60, 30}, colors::blue);
        CHECK(same(by_painter, by_members) == 0);

        // The painter's line style: a dashed draw_line is the dashed line.
        rgba_canvas styled = rgba_canvas::create(dim{w, h});
        rgba_canvas dashed = rgba_canvas::create(dim{w, h});
        WITH_TARGET(styled) {
            WITH_STATE() {
                set_line_style(line_style::dashed(5.0f, 2.0f));
                draw_line(point{1, 20}, point{46, 24}, colors::white);
            }
        }
        dashed.draw_line_dashed(point{1, 20}, point{46, 24}, 5, 2, colors::white);
        CHECK(same(styled, dashed) == 0);
        int lit = 0;
        for (int x = 0; x < w; ++x) {
            for (int y = 18; y < 27; ++y) {
                lit += styled.get_pixel(x, y) == colors::white ? 1 : 0;
            }
        }
        CHECK(lit > 20);
        CHECK(lit < 46);
    }

    TEST_CASE("the painter's state draws on a canvas, its pixel modes the members'; an entry is the nearest colour") {
        test::test_application app("canvas target state");
        rgba_canvas c = rgba_canvas::create(dim{8, 8});
        const color half_red{255, 0, 0, 128};
        WITH_TARGET(c) {
            draw_rect_fill(rect{0, 0, 2, 2}, half_red); // the painter's blend: blend, over opaque black
        }
        CHECK(near(c.get_pixel(0, 0), color{128, 0, 0, 255}, 2));
        c.draw_point(point{3, 0}, half_red);            // the canvas's: none
        CHECK(c.get_pixel(3, 0) == half_red);
        c.set_blend_mode(blend_mode::add);
        WITH_TARGET(c) {
            WITH_STATE() {
                set_draw_blend_mode(blend_mode::none);
                draw_point(point{4, 0}, half_red);      // not the canvas's add
            }
        }
        CHECK(c.get_pixel(4, 0) == half_red);
        c.set_blend_mode(blend_mode::none);

        // The painter's clip, in the canvas's pixels.
        c.clear(colors::black);
        painter_state clipped = get_painter_state();
        clipped.clip = rect{2, 3, 3, 2};
        WITH_TARGET(c) {
            WITH_STATE(clipped) {
                draw_rect_fill(rect{0, 0, 8, 8}, colors::white);
            }
        }
        int white = 0;
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                const bool inside = x >= 2 && x < 5 && y >= 3 && y < 5;
                CHECK((c.get_pixel(x, y) == colors::white) == inside);
                white += c.get_pixel(x, y) == colors::white ? 1 : 0;
            }
        }
        CHECK(white == 6);
        c.draw_rect_fill(rect{0, 0, 1, 1}, colors::red);  // the members are not clipped
        CHECK(c.get_pixel(0, 0) == colors::red);

        // An indexed canvas: a painter's colour is the nearest entry.
        indexed_canvas ic = indexed_canvas::create(dim{4, 4}, five());
        WITH_TARGET(ic) {
            draw_rect_fill(rect{0, 0, 2, 2}, color{250, 10, 10, 255});
            draw_point(point{3, 3}, colors::blue);
        }
        CHECK(ic.get_index(1, 1) == 1);
        CHECK(ic.get_index(3, 3) == 3);
        CHECK(ic.get_index(2, 2) == 0);
    }

    TEST_CASE("inside WITH_TARGET(canvas) render space and the camera's view are the canvas's pixels") {
        test::test_application app("canvas target space");
        // The texture bound outside is smaller than the canvas: its size is not the canvas's.
        texture target = make_target(8, 4);
        rgba_canvas c = rgba_canvas::create(dim{20, 10});
        WITH_TARGET(target) {
            WITH_TARGET(c, colors::black) {
                // A triangle reaching past the canvas fills it to its edges.
                draw_triangle_fill(point{-50, -50}, point{100, -50}, point{-50, 100}, colors::green);
                WITH_STATE() {
                    const camera view{.target = world_pos{0.0f, 0.0f}};
                    set_camera(view);
                    draw_point(world_pos{0.0f, 0.0f}, colors::red);
                    const world_bounds shown = visible_world_bounds(view);
                    CHECK(shown.size().x == doctest::Approx(20.0f));
                    CHECK(shown.size().y == doctest::Approx(10.0f));
                    const render_pos at = to_render_coords(world_pos{0.0f, 0.0f}, view);
                    CHECK(at.x == doctest::Approx(10.0f));
                    CHECK(at.y == doctest::Approx(5.0f));
                }
            }
        }
        CHECK(c.get_pixel(19, 9) == colors::green);
        CHECK(c.get_pixel(0, 0) == colors::green);
        CHECK(c.get_pixel(10, 5) == colors::red);
        CHECK(c.get_pixel(9, 5) == colors::green);
    }

    // Past zoom 1 a world pixel is a square of fractional size and place: its render pixels are
    // those whose centres it holds, a centre on its left or top edge in, as the GPU fills it.
    TEST_CASE("inside WITH_TARGET(canvas) a world triangle's squares past zoom 1 cover the pixels they hold") {
        test::test_application app("canvas target world squares");
        constexpr int cw = 24;
        constexpr int ch = 16;
        const auto triangle = [](float zoom, rgba_canvas& on) {
            WITH_TARGET(on, colors::black) {
                WITH_STATE() {
                    set_camera(camera{.target = world_pos{0.0f, 0.0f}, .zoom = zoom});
                    draw_triangle_fill(world_pos{0.0f, 0.0f}, world_pos{4.0f, 0.0f}, world_pos{0.0f, 4.0f},
                                       colors::white);
                }
            }
        };
        rgba_canvas at_one = rgba_canvas::create(dim{cw, ch});
        rgba_canvas at_zoom = rgba_canvas::create(dim{cw, ch});
        triangle(1.0f, at_one);
        triangle(1.5f, at_zoom);
        // The world pixels: at zoom 1 the world pixel (x, y) is the render pixel (12 + x, 8 + y).
        const auto first = [](double from) { return static_cast <int>(std::ceil(from - 0.5)); };
        std::set <std::pair <int, int>> expected;
        for (int y = 0; y < ch; ++y) {
            for (int x = 0; x < cw; ++x) {
                if (at_one.get_pixel(x, y) != colors::white) {
                    continue;
                }
                const double left = 12.0 + 1.5 * (x - 12);
                const double top = 8.0 + 1.5 * (y - 8);
                for (int py = first(top); py < first(top + 1.5); ++py) {
                    for (int px = first(left); px < first(left + 1.5); ++px) {
                        expected.insert({px, py});
                    }
                }
            }
        }
        std::set <std::pair <int, int>> drawn;
        for (int y = 0; y < ch; ++y) {
            for (int x = 0; x < cw; ++x) {
                if (at_zoom.get_pixel(x, y) == colors::white) {
                    drawn.insert({x, y});
                }
            }
        }
        CHECK(expected.size() > 20u);
        CHECK(drawn == expected);
    }

    TEST_CASE("a painter's draw on a canvas uploads at the next present(); WITH_TARGET(texture) inside draws there") {
        test::test_application app("canvas target nesting");
        rgba_canvas c = rgba_canvas::create(dim{8, 8});
        texture shown = make_target(8, 8);
        WITH_TARGET(shown) {
            c.present();
        }
        const std::uint64_t first = uploads(c);
        WITH_TARGET(c) {
        }
        WITH_TARGET(shown) {
            c.present();
        }
        CHECK(uploads(c) == first);
        WITH_TARGET(c) {
            draw_point(point{1, 1}, colors::red);
        }
        WITH_TARGET(shown) {
            c.present();
        }
        CHECK(uploads(c) == first + 1);
        WITH_TARGET(c) {
            clear(colors::blue);
        }
        WITH_TARGET(shown) {
            c.present();
        }
        CHECK(uploads(c) == first + 2);

        texture t = make_target(8, 8);
        WITH_TARGET(c, colors::black) {
            WITH_TARGET(t, colors::blue) {
                draw_point(point{2, 2}, colors::red);
            }
            draw_point(point{3, 3}, colors::green);
        }
        image painted = t.to_image();
        CHECK(pixel_at(painted, 2, 2) == colors::red);
        CHECK(pixel_at(painted, 3, 3) == colors::blue);
        CHECK(c.get_pixel(3, 3) == colors::green);
        CHECK(c.get_pixel(2, 2) == colors::black);

        WITH_TARGET(t, colors::black) {
            WITH_TARGET(c) {
                draw_point(point{4, 4}, colors::white);
            }
            draw_point(point{5, 5}, colors::white);
        }
        painted = t.to_image();
        CHECK(pixel_at(painted, 5, 5) == colors::white);
        CHECK(pixel_at(painted, 4, 4) == colors::black);
        CHECK(c.get_pixel(4, 4) == colors::white);
        CHECK(c.get_pixel(5, 5) == colors::black);

        rgba_canvas inner = rgba_canvas::create(dim{8, 8});
        WITH_TARGET(c, colors::black) {
            WITH_TARGET(inner, colors::black) {
                draw_point(point{6, 6}, colors::red);
            }
            draw_point(point{7, 7}, colors::red);
        }
        CHECK(inner.get_pixel(6, 6) == colors::red);
        CHECK(inner.get_pixel(7, 7) == colors::black);
        CHECK(c.get_pixel(7, 7) == colors::red);
        CHECK(c.get_pixel(6, 6) == colors::black);
    }

    TEST_CASE("inside WITH_TARGET(canvas) what only a GPU target takes is refused") {
        test::test_application app("canvas target refusals");
        rgba_canvas c = rgba_canvas::create(dim{8, 8});
        rgba_canvas other = rgba_canvas::create(dim{8, 8});
        texture t = make_target(4, 4);
        const std::array <render_pos, 4> corners{render_pos{0.0f, 0.0f}, render_pos{4.0f, 0.0f},
                                                 render_pos{4.0f, 4.0f}, render_pos{0.0f, 4.0f}};
        const std::array <vertex, 3> triangle{vertex{{0.0f, 0.0f}, colors::red}, vertex{{4.0f, 0.0f}, colors::red},
                                              vertex{{0.0f, 4.0f}, colors::red}};
        line_params gradient;
        gradient.width = 3.0f;
        gradient.length_gradient = {colors::red, colors::blue};
        const auto refused = doctest::Contains("WITH_TARGET(canvas)");
        WITH_TARGET(c) {
            CHECK_THROWS_WITH(draw_texture(t), refused);
            CHECK_THROWS_WITH(draw_texture(t), doctest::Contains("draw_texture"));
            CHECK_THROWS_WITH(draw_texture_quad(t, corners), doctest::Contains("draw_texture_quad"));
            const atlas_address picture{atlas_id{}, 0};
            CHECK_THROWS_WITH(draw_picture(point{0, 0}, picture), doctest::Contains("draw_picture"));
            CHECK_THROWS_WITH((void) draw_text(point{0, 0}, "x", font_id{}), doctest::Contains("draw_text"));
            CHECK_THROWS_WITH(draw_geometry(triangle), doctest::Contains("draw_geometry"));
            CHECK_THROWS_WITH(draw_mesh(rect{0, 0, 4, 4}, t, {}), doctest::Contains("draw_mesh"));
            CHECK_THROWS_WITH(push_layer(layer_id{}), refused);
            CHECK_THROWS_WITH(pop_layer(), refused);
            CHECK_THROWS_WITH(c.present(), doctest::Contains("present()"));
            CHECK_THROWS_WITH(other.present(), refused);
            CHECK_THROWS_WITH(draw_line(point{0, 0}, point{7, 7}, gradient), doctest::Contains("gradient"));
            // A gradient of one colour has no change.
            line_params one = gradient;
            one.length_gradient = {colors::green};
            CHECK_NOTHROW(draw_line(point{0, 4}, point{7, 4}, one));
        }
        CHECK(c.get_pixel(3, 4) == colors::green);
        CHECK(uploads(c) == 0);
        CHECK(uploads(other) == 0);
        // Outside the block they draw again.
        const texture u = make_target(4, 4);
        WITH_TARGET(t) {
            CHECK_NOTHROW(c.present());
            CHECK_NOTHROW(draw_texture(u));
        }
        CHECK(uploads(c) == 1);
    }

    TEST_CASE("clear() inside WITH_TARGET(canvas): transparent or entry 0; clear(c) and bind(c) fill as they are") {
        test::test_application app("canvas target clear");
        rgba_canvas c = rgba_canvas::create(dim{4, 4});
        c.clear(colors::red);
        WITH_TARGET(c) {
            clear();
        }
        CHECK(c.get_pixel(0, 0) == color{0, 0, 0, 0});
        CHECK(c.get_pixel(3, 3) == color{0, 0, 0, 0});
        painter_state clipped = get_painter_state();
        clipped.clip = rect{1, 1, 1, 1};
        const color half_green{0, 255, 0, 128};
        WITH_TARGET(c) {
            WITH_STATE(clipped) {
                clear(half_green);                    // no blend, no clip
            }
        }
        CHECK(c.get_pixel(0, 0) == half_green);
        CHECK(c.get_pixel(3, 3) == half_green);
        WITH_TARGET(c, colors::blue) {
        }
        CHECK(c.get_pixel(2, 1) == colors::blue);

        indexed_canvas ic = indexed_canvas::create(dim{4, 4}, five());
        ic.clear(3);
        WITH_TARGET(ic) {
            clear();
        }
        CHECK(ic.get_index(0, 0) == 0);
        CHECK(ic.get_index(3, 3) == 0);
        WITH_TARGET(ic) {
            clear(color{240, 240, 250, 255});
        }
        CHECK(ic.get_index(1, 2) == 4);
        WITH_TARGET(ic, 2) {
        }
        CHECK(ic.get_index(1, 2) == 2);
        WITH_TARGET(ic, colors::blue) {
        }
        CHECK(ic.get_index(1, 2) == 3);
    }

    TEST_CASE("a canvas_target_scope ends once, moves, and keeps its pixels alive") {
        test::test_application app("canvas target scope");
        rgba_canvas c = rgba_canvas::create(dim{4, 4});
        rgba_canvas d = rgba_canvas::create(dim{4, 4});
        texture t = make_target(4, 4);
        WITH_TARGET(t, colors::black) {
            {
                canvas_target_scope s = c.bind();
                canvas_target_scope moved = std::move(s);
                draw_point(point{1, 1}, colors::red);    // on c
                moved.end();
                moved.end();
                draw_point(point{2, 2}, colors::red);    // on t
            }
            draw_point(point{3, 3}, colors::green);      // on t: the moved-from scope ended nothing
            canvas_target_scope a = c.bind();
            a.end();
            a = d.bind();
            draw_point(point{0, 3}, colors::white);      // on d
            a = canvas_target_scope(std::move(a));
            draw_point(point{1, 3}, colors::white);      // on d still: moved out and back
            a.end();
            draw_point(point{0, 2}, colors::white);      // on t
            // Assigned the scope it began in: the assigned one ends first, back on c.
            canvas_target_scope outer = c.bind();
            canvas_target_scope inner = d.bind();
            inner = std::move(outer);
            draw_point(point{2, 0}, colors::white);      // on c
            inner.end();
            draw_point(point{3, 0}, colors::white);      // on t
            // Assigned one begun inside it: handed over, and ending it goes back to t.
            canvas_target_scope first = c.bind();
            first = d.bind();
            draw_point(point{3, 1}, colors::green);      // on d
            first.end();
            draw_point(point{3, 2}, colors::green);      // on t
        }
        const image painted = t.to_image();
        CHECK(c.get_pixel(1, 1) == colors::red);
        CHECK(c.get_pixel(2, 2) == colors::black);
        CHECK(pixel_at(painted, 2, 2) == colors::red);
        CHECK(pixel_at(painted, 3, 3) == colors::green);
        CHECK(pixel_at(painted, 1, 1) == colors::black);
        CHECK(d.get_pixel(0, 3) == colors::white);
        CHECK(d.get_pixel(1, 3) == colors::white);
        CHECK(pixel_at(painted, 0, 2) == colors::white);
        CHECK(pixel_at(painted, 0, 3) == colors::black);
        CHECK(c.get_pixel(2, 0) == colors::white);
        CHECK(d.get_pixel(2, 0) == colors::black);
        CHECK(pixel_at(painted, 3, 0) == colors::white);
        CHECK(pixel_at(painted, 2, 0) == colors::black);
        CHECK(d.get_pixel(3, 1) == colors::green);
        CHECK(c.get_pixel(3, 1) == colors::black);
        CHECK(pixel_at(painted, 3, 2) == colors::green);
        CHECK(pixel_at(painted, 3, 1) == colors::black);
        CHECK(c.get_pixel(3, 2) == colors::black);

        // Handed over, the first canvas may go: nothing points at it any more.
        {
            rgba_canvas gone = rgba_canvas::create(dim{4, 4});
            canvas_target_scope s = gone.bind();
            s = d.bind();
            gone = rgba_canvas::create(dim{4, 4});
            draw_point(point{0, 1}, colors::red);    // on d
        }
        CHECK(d.get_pixel(0, 1) == colors::red);

        // The scope keeps the pixels it draws into: the canvas assigned meanwhile is not drawn on.
        {
            canvas_target_scope s = c.bind();
            c = rgba_canvas::create(dim{4, 4});
            draw_point(point{0, 0}, colors::red);
        }
        CHECK(c.get_pixel(0, 0) == colors::black);

        rgba_canvas taken = std::move(c);
        CHECK_THROWS_WITH((void) c.bind(), doctest::Contains("moved from")); // NOLINT(bugprone-use-after-move)
    }

    TEST_CASE("pixel snapping rounds the painter's calls on a canvas, as on a texture") {
        test::test_application app("canvas target snapping");
        rgba_canvas c = rgba_canvas::create(dim{4, 4});
        // Unsnapped: the pixels whose centres lie inside, a centre on the left or top edge in.
        WITH_TARGET(c, colors::black) {
            draw_rect_fill(render_rect{0.5f, 0.5f, 2.0f, 2.0f}, colors::red);
        }
        CHECK(c.get_pixel(0, 0) == colors::red);
        CHECK(c.get_pixel(1, 1) == colors::red);
        CHECK(c.get_pixel(2, 2) == colors::black);
        {
            const snap_scope snapped(pixel_snap::logical);
            WITH_TARGET(c, colors::black) {
                draw_rect_fill(render_rect{0.5f, 0.5f, 2.0f, 2.0f}, colors::red);
            }
        }
        CHECK(c.get_pixel(0, 0) == colors::black);
        CHECK(c.get_pixel(1, 1) == colors::red);
        CHECK(c.get_pixel(2, 2) == colors::red);
    }
}
