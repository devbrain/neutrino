//
// Created by igor on 20/12/2026.
//
// The world_pos forms of the shape and text calls: through the camera, every
// length scaled by its zoom, one world pixel wide where no width is given, never under one
// render pixel, text at its own size.

#include <doctest/doctest.h>

#include <neutrino/video/painter/camera.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"

#include <onyx_font/bios_font.hh>

#include <functional>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace neutrino;

namespace {
    constexpr int side = 32;
    constexpr color ink{255, 255, 255, 255};
    constexpr float not_a_number = std::numeric_limits <float>::quiet_NaN();

    // What @p draw draws into a black side × side target, read back once it is no longer bound.
    image drawn(const std::function <void()>& draw) {
        auto t = texture::create(dim{side, side}, texture_access::target);
        REQUIRE(t.has_value());
        {
            auto scope = t->bind(colors::black);
            draw();
        }
        return t->to_image();
    }

    color at(const image& frame, int x, int y) {
        const auto px = frame.get_pixel(x, y);
        REQUIRE(px.has_value());
        return *px;
    }

    bool lit(const image& frame, int x, int y) {
        const color c = at(frame, x, y);
        return (c.r | c.g | c.b) != 0;
    }

    // The lit pixels of @p frame, row by row: '#' lit, '.' not, a row per line.
    std::vector <std::string> picture(const image& frame) {
        std::vector <std::string> rows;
        for (int y = 0; y < side; ++y) {
            std::string row;
            for (int x = 0; x < side; ++x) {
                row += lit(frame, x, y) ? '#' : '.';
            }
            rows.push_back(row);
        }
        return rows;
    }

    // @p frame scaled down by @p k: each k × k block one pixel, lit when its top-left is lit,
    // and only when the whole block agrees, so a world drawn at zoom k reads as at zoom 1.
    std::vector <std::string> shrunk(const image& frame, int k) {
        std::vector <std::string> rows;
        for (int y = 0; y + k <= side; y += k) {
            std::string row;
            for (int x = 0; x + k <= side; x += k) {
                const bool first = lit(frame, x, y);
                bool uniform = true;
                for (int dy = 0; dy < k; ++dy) {
                    for (int dx = 0; dx < k; ++dx) {
                        uniform = uniform && lit(frame, x + dx, y + dy) == first;
                    }
                }
                row += !uniform ? '?' : first ? '#' : '.';
            }
            rows.push_back(row);
        }
        return rows;
    }

    // The first @p n columns of the first @p n rows of @p rows.
    std::vector <std::string> corner_of(const std::vector <std::string>& rows, std::size_t n) {
        std::vector <std::string> out;
        for (std::size_t y = 0; y < n; ++y) {
            out.push_back(rows[y].substr(0, n));
        }
        return out;
    }

    int lit_count(const image& frame) {
        int n = 0;
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) {
                n += lit(frame, x, y) ? 1 : 0;
            }
        }
        return n;
    }

    // A camera whose world origin lands on render (0, 0) of the side × side target at @p zoom.
    camera at_origin(float zoom) {
        const float half = static_cast <float>(side) * 0.5f / zoom;
        return camera{.target = {half, half}, .zoom = zoom};
    }
}

TEST_SUITE("neutrino::world shapes") {
    TEST_CASE("at zoom 1 a world shape is its render form at the same pixels") {
        test::test_application app("world shapes zoom 1");
        set_camera(at_origin(1.0f));
        set_draw_color(ink);
        const auto same = [](const std::function <void()>& world, const std::function <void()>& render) {
            CHECK(picture(drawn(world)) == picture(drawn(render)));
        };
        same([] { draw_point(world_pos{3, 4}); }, [] { draw_point(render_pos{3, 4}); });
        same([] { draw_line(world_pos{2, 3}, world_pos{20, 9}); },
             [] { draw_line(render_pos{2, 3}, render_pos{20, 9}); });
        same([] { draw_line_dashed(world_pos{2, 3}, world_pos{28, 3}, 3, 2); },
             [] { draw_line_dashed(render_pos{2, 3}, render_pos{28, 3}, 3, 2); });
        same([] { draw_line_dotted(world_pos{2, 3}, world_pos{28, 3}, 3); },
             [] { draw_line_dotted(render_pos{2, 3}, render_pos{28, 3}, 3); });
        same([] { draw_cross(world_pos{10, 10}, 5); }, [] { draw_cross(render_pos{10, 10}, 5); });
        same([] { draw_arrow(world_pos{2, 2}, world_pos{20, 20}); },
             [] { draw_arrow(render_pos{2, 2}, render_pos{20, 20}); });
        same([] { draw_circle(world_pos{12, 12}, 7); }, [] { draw_circle(render_pos{12, 12}, 7); });
        same([] { draw_circle_fill(world_pos{12, 12}, 7); }, [] { draw_circle_fill(render_pos{12, 12}, 7); });
        same([] { draw_rect(world_bounds{{2, 3}, {12, 9}}); }, [] { draw_rect(rect{2, 3, 10, 6}); });
        same([] { draw_rect_fill(world_bounds{{2, 3}, {12, 9}}); }, [] { draw_rect_fill(rect{2, 3, 10, 6}); });
        same([] { draw_line_thick(world_pos{2, 3}, world_pos{20, 9}, 3); },
             [] { draw_line_thick(render_pos{2, 3}, render_pos{20, 9}, 3); });
        same([] { draw_line(world_pos{2, 3}, world_pos{20, 9}, line_params{.width = 3}); },
             [] { draw_line(render_pos{2, 3}, render_pos{20, 9}, line_params{.width = 3}); });
        same([] { draw_rect(world_bounds{{2, 3}, {12, 9}}, line_params{.width = 2}); },
             [] { draw_rect(rect{2, 3, 10, 6}, line_params{.width = 2}); });
        const world_pos wp[] = {{2, 2}, {20, 4}, {12, 20}};
        const render_pos rp[] = {{2, 2}, {20, 4}, {12, 20}};
        same([&] { draw_polyline(wp, line_params{.width = 2}, closed::yes); },
             [&] { draw_polyline(rp, line_params{.width = 2}, closed::yes); });
        same([&] { fill_polygon(wp); }, [&] { fill_polygon(rp); });
        same([] { draw_triangle(world_pos{2, 2}, world_pos{20, 5}, world_pos{9, 21}); },
             [] { draw_triangle(render_pos{2, 2}, render_pos{20, 5}, render_pos{9, 21}); });
        same([] { draw_triangle_fill(world_pos{2, 2}, world_pos{20, 5}, world_pos{9, 21}); },
             [] { draw_triangle_fill(render_pos{2, 2}, render_pos{20, 5}, render_pos{9, 21}); });
    }

    TEST_CASE("at zoom 2 the shapes with straight edges are their zoom-1 pictures, each pixel doubled") {
        test::test_application app("world shapes zoom 2");
        set_draw_color(ink);
        const auto doubled = [](const std::function <void()>& draw) {
            set_camera(at_origin(1.0f));
            const auto one = corner_of(picture(drawn(draw)), side / 2);
            set_camera(at_origin(2.0f));
            CHECK(shrunk(drawn(draw), 2) == one);
        };
        doubled([] { draw_point(world_pos{3, 4}); });
        doubled([] { draw_line(world_pos{2, 3}, world_pos{13, 3}); });                 // across
        doubled([] { draw_line(world_pos{3, 2}, world_pos{3, 13}); });                 // down
        doubled([] { draw_line_dashed(world_pos{1, 3}, world_pos{14, 3}, 3, 2); });
        doubled([] { draw_line_dotted(world_pos{1, 3}, world_pos{14, 3}, 3); });
        doubled([] { draw_rect(world_bounds{{2, 3}, {12, 9}}); });
        doubled([] { draw_rect(world_bounds{{2, 3}, {4, 9}}); });                     // two across: filled
        doubled([] { draw_rect_fill(world_bounds{{2, 3}, {12, 9}}); });
        doubled([] { draw_line(world_pos{2, 3}, world_pos{13, 3}, line_params{.width = 3}); });
        doubled([] { draw_rect(world_bounds{{2, 3}, {12, 9}}, line_params{.width = 1}); });
        doubled([] { draw_rect(world_bounds{{2, 3}, {12, 4}}, line_params{.width = 1}); }); // one high
        doubled([] {
            push_state();
            set_line_style(line_style::dashed(3, 2, 1));
            draw_line(world_pos{1, 3}, world_pos{14, 3});
            pop_state();
        });
        doubled([] {
            const world_pos corners[] = {{2, 2}, {12, 2}, {12, 9}, {2, 9}};
            fill_polygon(corners);
        });
        doubled([] { draw_triangle(world_pos{1, 1}, world_pos{14, 4}, world_pos{5, 14}); });
        doubled([] { draw_triangle_fill(world_pos{1, 1}, world_pos{14, 4}, world_pos{5, 14}); });
        doubled([] { draw_triangle_fill(world_pos{3, 3}, world_pos{3, 3}, world_pos{3, 3}); }); // one pixel
        // A line from a world pixel to itself is that pixel, as a render one is on GPU renderers
        // (SDL's software renderer draws nothing there).
        set_camera(at_origin(2.0f));
        const image same = drawn([] { draw_line(world_pos{5, 5}, world_pos{5, 5}); });
        CHECK(lit_count(same) == 4);
        CHECK(lit(same, 10, 10));
        CHECK(lit(same, 11, 11));
    }

    TEST_CASE("the zoom scales the circles' radii, the arrow's head and stroke, and the cross's size") {
        test::test_application app("world shapes curves");
        set_draw_color(ink);
        // A circle of radius 5 about (7, 7): at zoom 1, 11 pixels across; at zoom 2, 22.
        set_camera(at_origin(1.0f));
        const auto across = [](const image& frame, int y) {
            int n = 0;
            for (int x = 0; x < side; ++x) {
                n += lit(frame, x, y) ? 1 : 0;
            }
            return n;
        };
        CHECK(across(drawn([] { draw_circle_fill(world_pos{7, 7}, 5); }), 7) == 11);
        set_camera(at_origin(2.0f));
        const image disc = drawn([] { draw_circle_fill(world_pos{7, 7}, 5); });
        CHECK(across(disc, 15) == 22);
        CHECK(lit(disc, 4, 15));
        CHECK(lit(disc, 25, 15));
        CHECK_FALSE(lit(disc, 3, 15));
        CHECK_FALSE(lit(disc, 26, 15));
        // Its ring is a world pixel, two render pixels, wide on each side, the outer edge where
        // the disc's is. (On GPU renderers the right side is 24-25 too; SDL's software renderer
        // cuts the ring's corners to whole pixels and moves it one left.)
        const image ring = drawn([] { draw_circle(world_pos{7, 7}, 5); });
        CHECK(across(ring, 15) == 4);
        CHECK(lit(ring, 4, 15));
        CHECK(lit(ring, 5, 15));
        CHECK_FALSE(lit(ring, 6, 15));
        CHECK_FALSE(lit(ring, 15, 15));
        // A cross of size 5 at zoom 2 spans 10 pixels, its strokes 2 wide.
        const image cross = drawn([] { draw_cross(world_pos{7, 7}, 5); });
        set_camera(at_origin(1.0f));
        const image cross_one = drawn([] { draw_cross(world_pos{7, 7}, 5); });
        CHECK(lit_count(cross) > 3 * lit_count(cross_one));

        // An arrow's head and stroke too: from (2, 7) to (12, 7), its head 4 long at 30 degrees,
        // spreads 4 · sin 30° = 2 each side of the shaft at zoom 1, twice that at zoom 2, and
        // its one-pixel stroke is two pixels thick there.
        const auto rows_lit = [](const image& frame) {
            int n = 0;
            for (int y = 0; y < side; ++y) {
                bool any = false;
                for (int x = 0; x < side; ++x) {
                    any = any || lit(frame, x, y);
                }
                n += any ? 1 : 0;
            }
            return n;
        };
        const auto down = [](const image& frame, int x) {
            int n = 0;
            for (int y = 0; y < side; ++y) {
                n += lit(frame, x, y) ? 1 : 0;
            }
            return n;
        };
        const image arrow_one = drawn([] { draw_arrow(world_pos{2, 7}, world_pos{12, 7}, 4, 30); });
        set_camera(at_origin(2.0f));
        const image arrow_two = drawn([] { draw_arrow(world_pos{2, 7}, world_pos{12, 7}, 4, 30); });
        CHECK(rows_lit(arrow_one) == 5);
        // Twice the rows at zoom 2: 10, or 9 where the software renderer cuts the round ends'
        // fractional corners to whole pixels.
        CHECK(rows_lit(arrow_two) >= 2 * rows_lit(arrow_one) - 1);
        CHECK(down(arrow_one, 4) == 1);                           // the shaft, far from the head
        CHECK(down(arrow_two, 8) == 2);
    }

    TEST_CASE("past zoom 1 a pattern keeps its lengths in world pixels") {
        test::test_application app("world shapes patterns");
        set_draw_color(ink);
        set_camera(at_origin(4.0f));
        // Dashes of 2 and gaps of 1 world pixels: 8 and 4 render pixels, from the first one's edge.
        const image dashed = drawn([] { draw_line_dashed(world_pos{0, 1}, world_pos{7, 1}, 2, 1); });
        std::string row;
        for (int x = 0; x < side; ++x) {
            row += lit(dashed, x, 5) ? '#' : '.';
        }
        CHECK(row == "########....########....########");
        // The line style's offset scales too: one pixel into a 3-pixel period.
        const image shifted = drawn([] {
            push_state();
            set_line_style(line_style::dashed(2, 1, 1));
            draw_line(world_pos{0, 1}, world_pos{7, 1});
            pop_state();
        });
        row.clear();
        for (int x = 0; x < side; ++x) {
            row += lit(shifted, x, 5) ? '#' : '.';
        }
        CHECK(row == "####....########....########....");
    }

    TEST_CASE("past zoom 1 a line covers its end world pixels; under it, one render pixel stays") {
        test::test_application app("world shapes floor");
        set_draw_color(ink);
        set_camera(at_origin(4.0f));
        // From world (1, 1) to (5, 1): render x 4..23, y 4..7.
        const image wide = drawn([] { draw_line(world_pos{1, 1}, world_pos{5, 1}); });
        CHECK(lit_count(wide) == 20 * 4);
        CHECK(lit(wide, 4, 4));
        CHECK(lit(wide, 23, 7));
        CHECK_FALSE(lit(wide, 3, 4));
        CHECK_FALSE(lit(wide, 24, 4));
        // A given width of half a world pixel is two render pixels.
        const image half = drawn([] { draw_line(world_pos{1, 1}, world_pos{5, 1}, line_params{.width = 0.5f}); });
        CHECK(lit_count(half) == 20 * 2);

        set_camera(at_origin(0.25f));
        // Zoomed out, a line still draws one pixel wide, and a point one pixel. World x 0..120 is
        // render 0..30; where its ends fall in their pixels is the renderer's to round.
        const image thin = drawn([] { draw_line(world_pos{0, 4}, world_pos{120, 4}); });
        CHECK(lit_count(thin) >= 30);
        CHECK(lit_count(thin) <= 31);
        int rows = 0;
        for (int y = 0; y < side; ++y) {
            rows += lit(thin, 15, y) ? 1 : 0;
        }
        CHECK(rows == 1);
        CHECK(lit_count(drawn([] { draw_point(world_pos{40, 40}); })) == 1);
        CHECK(lit_count(drawn([] { draw_line_thick(world_pos{0, 4}, world_pos{120, 4}, 1); })) >= 30);
        // Dashes and gaps shrink with the zoom to a pixel at the least, so the line is still
        // dashed: a pixel on, a pixel off.
        const image dashes = drawn([] { draw_line_dashed(world_pos{0, 4}, world_pos{120, 4}, 2, 2); });
        CHECK(lit_count(dashes) >= 14);
        CHECK(lit_count(dashes) <= 16);
    }

    TEST_CASE("text at a world_pos lands where the camera puts it, at the font's own size") {
        test::test_application app("world shapes text");
        const font f = font::create(bios_font::cga_8x8);
        set_draw_color(ink);
        set_camera(at_origin(2.0f));
        // World (3, 2) is render (6, 4).
        const image world = drawn([&] { (void) draw_text(world_pos{3, 2}, "A", f); });
        set_camera(at_origin(1.0f));
        const image render = drawn([&] { (void) draw_text(point{6, 4}, "A", f); });
        CHECK(picture(world) == picture(render));
    }

    TEST_CASE("a world shape needs a camera, and refuses bad widths, lengths and sizes") {
        test::test_application app("world shapes refusals");
        const auto no_camera = [](const std::function <void()>& draw) {
            CHECK_THROWS_WITH(drawn(draw), doctest::Contains("set_camera"));
        };
        no_camera([] { draw_point(world_pos{1, 1}); });
        no_camera([] { draw_line(world_pos{1, 1}, world_pos{4, 4}); });
        no_camera([] { draw_rect(world_bounds{{1, 1}, {4, 4}}); });
        no_camera([] { draw_rect_fill(world_bounds{{1, 1}, {4, 4}}); });
        no_camera([] { draw_circle(world_pos{4, 4}, 2); });
        no_camera([] { draw_triangle(world_pos{1, 1}, world_pos{4, 1}, world_pos{4, 4}); });
        no_camera([] { draw_triangle_fill(world_pos{1, 1}, world_pos{4, 1}, world_pos{4, 4}); });
        no_camera([] { draw_line(world_pos{1, 1}, world_pos{4, 4}, line_params{}); });
        no_camera([] {
            const world_pos p[] = {{1, 1}, {4, 1}, {4, 4}};
            fill_polygon(p);
        });

        set_camera(at_origin(2.0f));
        const auto refused = [](const std::function <void()>& draw, const char* says) {
            CHECK_THROWS_WITH(drawn(draw), doctest::Contains(says));
        };
        refused([] { draw_line_thick(world_pos{1, 1}, world_pos{4, 4}, 0); }, "width");
        refused([] { draw_line_thick(world_pos{1, 1}, world_pos{4, 4}, not_a_number); }, "width");
        refused([] { draw_line_dashed(world_pos{1, 1}, world_pos{4, 4}, -1, 2); }, "dash");
        refused([] { draw_line_dashed(world_pos{1, 1}, world_pos{4, 4}, 2, 0); }, "gap");
        refused([] { draw_line_dotted(world_pos{1, 1}, world_pos{4, 4}, 0); }, "spacing");
        refused([] { draw_circle(world_pos{4, 4}, -1); }, "radius");
        refused([] { draw_circle_fill(world_pos{4, 4}, not_a_number); }, "radius");
        refused([] { draw_cross(world_pos{4, 4}, -1); }, "size");
        refused([] { draw_arrow(world_pos{1, 1}, world_pos{4, 4}, 8, 30, 0); }, "thickness");
        refused([] { draw_line(world_pos{1, 1}, world_pos{4, 4}, line_params{.width = 0}); }, "width");
        refused([] { draw_point(world_pos{not_a_number, 1}); }, "not finite");
        refused([] { draw_triangle(world_pos{1, 1}, world_pos{4, not_a_number}, world_pos{4, 4}); },
                "not finite");
        refused([] { draw_triangle_fill(world_pos{not_a_number, 1}, world_pos{4, 1}, world_pos{4, 4}); },
                "not finite");
        set_camera(at_origin(1.0f));
        refused([] { draw_triangle(world_pos{1, 1}, world_pos{4, not_a_number}, world_pos{4, 4}); },
                "not finite");
    }

    TEST_CASE("past zoom 1 a triangle's grid is set by its topmost, leftmost corner, wherever the camera is") {
        test::test_application app("world triangles grid");
        set_draw_color(ink);
        set_camera(at_origin(2.0f));
        const image drawn_whole = drawn([] {
            draw_triangle_fill(world_pos{12, 5}, world_pos{2, 2}, world_pos{4, 12});
        });
        CHECK(lit_count(drawn_whole) > 40);
        const auto whole = picture(drawn_whole);
        // Half a world pixel further on is one render pixel further on: the grid moves with the
        // topmost corner, given second here, and the others are taken in whole world pixels
        // from it.
        const auto half = picture(drawn([] {
            draw_triangle_fill(world_pos{12.6f, 5.4f}, world_pos{2.5f, 2.5f}, world_pos{4.4f, 12.6f});
        }));
        for (int y = 0; y + 1 < side; ++y) {
            const auto row = static_cast <std::size_t>(y);
            CHECK(half[row + 1].substr(1) == whole[row].substr(0, side - 1));
        }
        // Far out in the world, with the camera there, the triangle is the same.
        const float far = 1.0e5f;
        set_camera(camera{.target = {far + 8.0f, far + 8.0f}, .zoom = 2.0f});
        CHECK(picture(drawn([far] {
                  draw_triangle_fill(world_pos{far + 2, far + 2}, world_pos{far + 12, far + 5},
                                     world_pos{far + 4, far + 12});
              })) == whole);
        // A corner two billion world pixels above the camera: the part on the target is drawn,
        // its edges running almost straight down to the corners below.
        set_camera(at_origin(2.0f));
        const image tall = drawn([] {
            draw_triangle_fill(world_pos{7, -2.0e9f}, world_pos{2, 14}, world_pos{12, 14});
        });
        CHECK(lit(tall, 14, 0));
        CHECK_FALSE(lit(tall, 2, 0));
        CHECK(lit(tall, 4, 28));
        CHECK(lit(tall, 25, 28));
        CHECK_FALSE(lit(tall, 14, 30));
        // A camera as far out as a float reaches, a triangle across all of it: only the
        // target's rows are worked out, however far apart the coordinates are.
        constexpr float edge = 3.0e38f;
        set_camera(camera{.target = {edge, edge}, .zoom = 2.0f});
        const image vast = drawn([] {
            draw_triangle_fill(world_pos{-edge, -edge}, world_pos{edge, -edge}, world_pos{edge, edge});
        });
        CHECK(lit_count(vast) <= side * side);
    }
}
