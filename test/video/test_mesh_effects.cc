//
// The built-in mesh effects (painter.md §2.18, R60): each one's corners against its formula, a
// pixel test of each read back from a target, advance(), the checks, and the seam test that sets
// the default grid.
//
// The software renderer the tests run on cuts vertices to whole pixels: pixel tests use shapes
// whose corners land on whole pixels, or look at pixels away from the edges.
//
#include <doctest/doctest.h>

#include <neutrino/video/device.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/painter/draw_mesh.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/painter/mesh_effects.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <utility>
#include <vector>

using namespace neutrino;
using namespace std::chrono_literals;

namespace {
    constexpr int target_size = 32;

    color pixel_of(int x, int y) {
        return color{static_cast <std::uint8_t>(40 + 50 * x), static_cast <std::uint8_t>(40 + 50 * y), 200, 255};
    }

    texture picture_texture(dim size) {
        auto b = rgba_image_builder(size);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, pixel_of(x, y));
            }
        }
        auto t = texture::from_image(std::move(b).build());
        REQUIRE(t.has_value());
        return std::move(*t);
    }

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
        const auto near = [&](std::uint8_t p, std::uint8_t q) { return std::abs(int{p} - int{q}) <= tolerance; };
        return near(a.r, b.r) && near(a.g, b.g) && near(a.b, b.b);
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

    // The grid as the effects left it: drawn over 16 x 8 render pixels at the target's top-left,
    // 4 x 2 cells (corners 4 pixels apart), recorded by an effect added last.
    struct corners_after {
        int cols{0};
        std::vector <vertex> corners;

        [[nodiscard]] const vertex& operator()(int col, int row) const {
            return corners.at(static_cast <std::size_t>(row * (cols + 1) + col));
        }
    };

    corners_after run(const texture& source, std::initializer_list <mesh_effect> effects, grid_size grid = {4, 2},
                      const rect& dst = rect{0, 0, 16, 8}) {
        corners_after out;
        std::vector <mesh_effect> all(effects);
        all.emplace_back([&](mesh_grid& g) {
            out.cols = g.cols();
            out.corners.assign(g.corners().begin(), g.corners().end());
        });
        const target t;
        draw_mesh(dst, source, all, {.grid = grid});
        return out;
    }

    bool at_place(const vertex& v, float x, float y, float eps = 1e-4f) {
        return std::abs(v.position.x - x) <= eps && std::abs(v.position.y - y) <= eps;
    }

    // The laid position of corner (col, row) of the 16 x 8 grid of 4 x 2 cells.
    render_pos laid(int col, int row) {
        return {4.0f * static_cast <float>(col), 4.0f * static_cast <float>(row)};
    }

    // An effect run first, so the shape is no longer the grid as laid: the top row moves 8 up
    // (rows at y -8, 4, 8; the box 16 x 16 from (0, -8)), or the left column 8 left (columns
    // at x -8, 4, 8, 12, 16; the box 24 x 8 from (-8, 0)). An effect that measured on the
    // grid as laid (place()) instead of on the box would land elsewhere.
    void top_row_up(mesh_grid& g) {
        for (int col = 0; col <= g.cols(); ++col) {
            g.at(col, 0).position.y -= 8.0f;
        }
    }

    void left_column_out(mesh_grid& g) {
        for (int row = 0; row <= g.rows(); ++row) {
            g.at(0, row).position.x -= 8.0f;
        }
    }
}

TEST_SUITE("neutrino::video::mesh_effects") {
    TEST_CASE("a default-made effect changes nothing") {
        test::test_application app("mesh_effects defaults");
        const texture source = picture_texture({4, 2});
        const corners_after plain = run(source, {});
        const std::array <mesh_effect, 7> effects{wave_horizontal{}, wave_vertical{}, skew_horizontal{},
                                                  skew_vertical{}, perspective{}, pinch_punch{}, rotate_3d{}};
        for (const mesh_effect& e : effects) {
            const corners_after after = run(source, {e});
            REQUIRE(after.corners.size() == plain.corners.size());
            for (std::size_t i = 0; i < plain.corners.size(); ++i) {
                CHECK(at_place(after.corners[i], plain.corners[i].position.x, plain.corners[i].position.y));
                CHECK(after.corners[i].color == plain.corners[i].color);
                CHECK(after.corners[i].uv.u == plain.corners[i].uv.u);
                CHECK(after.corners[i].uv.v == plain.corners[i].uv.v);
            }
        }
    }

    TEST_CASE("the waves move rows sideways and columns up and down along a sine") {
        test::test_application app("mesh_effects waves");
        const texture source = picture_texture({4, 2});

        // Rows at v = 0, 0.5, 1; a quarter wave in: 2 sin(2π(v + 0.25)) = 2, -2, 2.
        const corners_after h = run(source, {wave_horizontal{.amplitude = 2, .frequency = 1, .phase = 0.25f}});
        const std::array <float, 3> row_offset{2.0f, -2.0f, 2.0f};
        for (int row = 0; row <= 2; ++row) {
            for (int col = 0; col <= 4; ++col) {
                CHECK(at_place(h(col, row), laid(col, row).x + row_offset[static_cast <std::size_t>(row)],
                               laid(col, row).y));
            }
        }
        // Columns at u = 0, 0.25, 0.5, 0.75, 1; half a wave across: 3 sin(πu).
        const corners_after v = run(source, {wave_vertical{.amplitude = 3, .frequency = 0.5f}});
        for (int col = 0; col <= 4; ++col) {
            const float offset = 3.0f * std::sin(std::numbers::pi_v <float> * static_cast <float>(col) / 4.0f);
            for (int row = 0; row <= 2; ++row) {
                CHECK(at_place(v(col, row), laid(col, row).x, laid(col, row).y + offset));
            }
        }

        SUBCASE("the wave is laid on the grid, not on the shape the effects before left") {
            // The top row moved up first: the rows keep their places in the grid (v 0, 0.5, 1),
            // so their offsets are as before.
            const corners_after moved = run(source, {top_row_up,
                                                     wave_horizontal{.amplitude = 2, .frequency = 1, .phase = 0.25f}});
            CHECK(at_place(moved(0, 0), 2.0f, -8.0f));
            CHECK(at_place(moved(0, 1), -2.0f, 4.0f));
            CHECK(at_place(moved(0, 2), 2.0f, 8.0f));
        }

        SUBCASE("pixels: a row moved by a whole wave's crest") {
            // Half a wave down the grid of one column and two rows: the middle row moves 4 pixels
            // right, the top and bottom rows stay. At the middle row, the picture starts at x = 4.
            const texture wide = picture_texture({4, 2});
            const image frame = drawn([&] {
                draw_mesh(rect{0, 0, 16, 16}, wide, {wave_horizontal{.amplitude = 4, .frequency = 0.5f}},
                          {.grid = {1, 2}});
            });
            CHECK(!lit(frame, 2, 8));
            CHECK(lit(frame, 5, 8));
            CHECK(lit(frame, 19, 8));
            CHECK(!lit(frame, 21, 8));
            CHECK(lit(frame, 1, 0));
            CHECK(!lit(frame, 17, 0));
        }

        SUBCASE("pixels: a column moved by a whole wave's crest") {
            // The same across: the middle column moves 4 pixels down, the left and right stay.
            const texture tall = picture_texture({2, 4});
            const image frame = drawn([&] {
                draw_mesh(rect{0, 0, 16, 16}, tall, {wave_vertical{.amplitude = 4, .frequency = 0.5f}},
                          {.grid = {2, 1}});
            });
            CHECK(!lit(frame, 8, 2));
            CHECK(lit(frame, 8, 5));
            CHECK(lit(frame, 8, 19));
            CHECK(!lit(frame, 8, 21));
            CHECK(lit(frame, 0, 1));
            CHECK(!lit(frame, 0, 17));
        }
    }

    TEST_CASE("the skews turn the edges about the middle, clockwise as rotations are") {
        test::test_application app("mesh_effects skews");
        const texture source = picture_texture({4, 2});
        // 45°: the vertical edges lean one pixel across for each pixel down; the middle row stays.
        const corners_after h = run(source, {skew_horizontal{.angle = 45}});
        for (int col = 0; col <= 4; ++col) {
            CHECK(at_place(h(col, 0), laid(col, 0).x + 4.0f, 0.0f));
            CHECK(at_place(h(col, 1), laid(col, 1).x, 4.0f));
            CHECK(at_place(h(col, 2), laid(col, 2).x - 4.0f, 8.0f));
        }
        // -45°: the right side up, the left side down, about the middle column (x = 8).
        const corners_after v = run(source, {skew_vertical{.angle = -45}});
        for (int row = 0; row <= 2; ++row) {
            CHECK(at_place(v(0, row), 0.0f, laid(0, row).y + 8.0f));
            CHECK(at_place(v(2, row), 8.0f, laid(2, row).y));
            CHECK(at_place(v(4, row), 16.0f, laid(4, row).y - 8.0f));
        }

        SUBCASE("about the middle of the shape's box, not of the grid as laid") {
            // Box y -8..8, middle 0: row 1 (y 4) moves 4 left, not 0.
            const corners_after h_moved = run(source, {top_row_up, skew_horizontal{.angle = 45}});
            CHECK(at_place(h_moved(0, 0), 8.0f, -8.0f));
            CHECK(at_place(h_moved(0, 1), -4.0f, 4.0f));
            CHECK(at_place(h_moved(0, 2), -8.0f, 8.0f));
            // Box x -8..16, middle 4: column 1 (x 4) stays, column 2 (x 8) moves 4 down.
            const corners_after v_moved = run(source, {left_column_out, skew_vertical{.angle = 45}});
            CHECK(at_place(v_moved(0, 0), -8.0f, -12.0f));
            CHECK(at_place(v_moved(1, 0), 4.0f, 0.0f));
            CHECK(at_place(v_moved(2, 0), 8.0f, 4.0f));
        }

        SUBCASE("pixels: skew_horizontal") {
            // 16 x 16 at (8, 8), slanted 45°: the top edge goes right 8, the bottom edge left 8.
            const texture square = picture_texture({4, 4});
            const image frame = drawn([&] {
                draw_mesh(rect{8, 8, 16, 16}, square, {skew_horizontal{.angle = 45}}, {.grid = {1, 1}});
            });
            CHECK(!lit(frame, 10, 9));  // the top's left end, moved right
            CHECK(lit(frame, 29, 9));   // ... and its right end
            CHECK(lit(frame, 3, 22));   // the bottom's left end, moved left
            CHECK(!lit(frame, 20, 22)); // ... and its right end
            CHECK(lit(frame, 16, 16));  // the middle stays
        }

        SUBCASE("pixels: skew_vertical") {
            // 16 x 16 at (8, 8), slanted 45° by skew_vertical: the right edge goes down 8, the left
            // edge up 8.
            const texture square = picture_texture({4, 4});
            const image frame = drawn([&] {
                draw_mesh(rect{8, 8, 16, 16}, square, {skew_vertical{.angle = 45}}, {.grid = {1, 1}});
            });
            CHECK(lit(frame, 9, 4));    // the left edge's top, moved up
            CHECK(!lit(frame, 9, 20));  // ... and its bottom
            CHECK(!lit(frame, 22, 9));  // the right edge's top, moved down
            CHECK(lit(frame, 22, 28));  // ... and its bottom
            CHECK(lit(frame, 16, 16));  // the middle stays
        }
    }

    TEST_CASE("perspective narrows the rows from top to bottom about each row's middle") {
        test::test_application app("mesh_effects perspective");
        const texture source = picture_texture({4, 2});
        const corners_after p = run(source, {perspective{.top = 0.5f, .bottom = 1.0f}});
        for (int col = 0; col <= 4; ++col) {
            const float x = laid(col, 0).x;
            CHECK(at_place(p(col, 0), 8.0f + (x - 8.0f) * 0.5f, 0.0f));
            CHECK(at_place(p(col, 1), 8.0f + (x - 8.0f) * 0.75f, 4.0f));
            CHECK(at_place(p(col, 2), x, 8.0f));
        }
        SUBCASE("a row moved first keeps its own middle") {
            const corners_after moved = run(source, {[](mesh_grid& g) {
                for (int col = 0; col <= g.cols(); ++col) {
                    g.at(col, 0).position.x += 10.0f;
                }
            }, perspective{.top = 0.5f, .bottom = 1.0f}});
            CHECK(at_place(moved(0, 0), 14.0f, 0.0f));
            CHECK(at_place(moved(4, 0), 22.0f, 0.0f));
        }
        SUBCASE("pixels") {
            const texture square = picture_texture({4, 4});
            const image frame = drawn([&] {
                draw_mesh(rect{0, 0, 32, 32}, square, {perspective{.top = 0.5f, .bottom = 1.0f}}, {.grid = {1, 8}});
            });
            CHECK(!lit(frame, 4, 0));
            CHECK(lit(frame, 9, 0));
            CHECK(lit(frame, 22, 0));
            CHECK(!lit(frame, 28, 0));
            CHECK(lit(frame, 1, 31));
            CHECK(lit(frame, 30, 31));
            // The top row shows the whole picture's width: its left and right texels.
            CHECK(same_rgb(at(frame, 9, 0), pixel_of(0, 0)));
            CHECK(same_rgb(at(frame, 22, 0), pixel_of(3, 0)));
        }
    }

    TEST_CASE("pinch_punch pushes the corners near its centre out, or pulls them in") {
        test::test_application app("mesh_effects pinch_punch");
        const texture source = picture_texture({4, 2});
        // Centre (8, 4); corner (1, 1) at (4, 4) is a quarter of the width away: reach 0.5,
        // factor 1 + amount / 4.
        const corners_after out = run(source, {pinch_punch{.radius = 0.5f, .amount = 1}});
        CHECK(at_place(out(1, 1), 3.0f, 4.0f));
        CHECK(at_place(out(3, 1), 13.0f, 4.0f));
        CHECK(at_place(out(2, 1), 8.0f, 4.0f));  // the centre itself stays
        CHECK(at_place(out(0, 0), 0.0f, 0.0f));  // beyond the radius
        CHECK(at_place(out(2, 0), 8.0f, 0.0f));  // exactly at it
        const corners_after in = run(source, {pinch_punch{.radius = 0.5f, .amount = -1}});
        CHECK(at_place(in(1, 1), 5.0f, 4.0f));
        // A centre given in pixels, on the box.
        const corners_after left = run(source, {pinch_punch{.centre = anchor::pixel(4, 4), .radius = 0.5f, .amount = 1}});
        CHECK(at_place(left(1, 1), 4.0f, 4.0f));
        CHECK(at_place(left(2, 1), 9.0f, 4.0f));
        CHECK(at_place(run(source, {pinch_punch{.radius = 0.0f, .amount = 1}})(1, 1), 4.0f, 4.0f));

        SUBCASE("measured on the shape's box, not on the grid as laid") {
            // Box 16 x 16 from (0, -8): centre (8, 0). Corner (1, 1) at (4, 4) is (-1/4, 1/4) of
            // the box away.
            const corners_after moved = run(source, {top_row_up, pinch_punch{.radius = 0.5f, .amount = 1}});
            const float reach = 1.0f - std::sqrt(0.125f) / 0.5f;
            const float factor = 1.0f + reach * reach;
            CHECK(at_place(moved(1, 1), 8.0f - 4.0f * factor, 4.0f * factor));
        }

        SUBCASE("pixels: a bulge shows the middle of the picture larger") {
            const texture square = picture_texture({4, 4});
            const image plain = drawn([&] { draw_mesh(rect{0, 0, 32, 32}, square, {}); });
            const image bulged = drawn([&] {
                draw_mesh(rect{0, 0, 32, 32}, square, {pinch_punch{.radius = 0.5f, .amount = 1}}, {.grid = {16, 16}});
            });
            // At (7, 16) the plain picture shows column 0; bulged, column 1 reaches out to it.
            CHECK(same_rgb(at(plain, 7, 16), pixel_of(0, 2)));
            CHECK(same_rgb(at(bulged, 7, 16), pixel_of(1, 2)));
            // The corners stay.
            CHECK(same_rgb(at(bulged, 1, 1), pixel_of(0, 0)));
            CHECK(same_rgb(at(bulged, 30, 30), pixel_of(3, 3)));
        }
    }

    TEST_CASE("rotate_3d turns the shape about its pivot and projects it") {
        test::test_application app("mesh_effects rotate_3d");
        const texture source = picture_texture({4, 2});

        SUBCASE("roll turns it clockwise in its plane") {
            // About the centre (8, 4): the top-left corner (-8, -4) goes to (4, -8).
            const corners_after r = run(source, {rotate_3d{.roll = 90}});
            CHECK(at_place(r(0, 0), 12.0f, -4.0f));
            CHECK(at_place(r(4, 2), 4.0f, 12.0f));
            // About the top-left.
            const corners_after tl = run(source, {rotate_3d{.roll = 90, .pivot = anchor::top_left}});
            CHECK(at_place(tl(0, 0), 0.0f, 0.0f));
            CHECK(at_place(tl(4, 2), -8.0f, 16.0f));
        }
        SUBCASE("yaw turns it about its vertical axis: at 180 it is mirrored, at 90 edge-on") {
            const corners_after half = run(source, {rotate_3d{.yaw = 180, .perspective = 0}});
            CHECK(at_place(half(0, 0), 16.0f, 0.0f));
            CHECK(at_place(half(4, 2), 0.0f, 8.0f));
            const corners_after edge = run(source, {rotate_3d{.yaw = 90, .perspective = 0}});
            for (const vertex& v : edge.corners) {
                CHECK(v.position.x == doctest::Approx(8.0f).epsilon(1e-5));
            }
        }
        SUBCASE("with perspective the side going away comes out smaller") {
            // Eye 2 x 16 = 32 away; the right edge (x 8 from the pivot) goes 8 sin 60 away.
            const corners_after r = run(source, {rotate_3d{.yaw = 60}});
            const float c = std::cos(std::numbers::pi_v <float> / 3.0f);
            const float s = std::sin(std::numbers::pi_v <float> / 3.0f);
            const float far_scale = 32.0f / (32.0f + 8.0f * s);
            const float near_scale = 32.0f / (32.0f - 8.0f * s);
            CHECK(at_place(r(4, 0), 8.0f + 8.0f * c * far_scale, 4.0f - 4.0f * far_scale));
            CHECK(at_place(r(0, 0), 8.0f - 8.0f * c * near_scale, 4.0f - 4.0f * near_scale));
            // pitch: the top goes away.
            const corners_after p = run(source, {rotate_3d{.pitch = 60}});
            const float top_scale = 32.0f / (32.0f + 4.0f * s);
            CHECK(at_place(p(0, 0), 8.0f - 8.0f * top_scale, 4.0f - 4.0f * c * top_scale));
        }
        SUBCASE("roll, then yaw, then pitch") {
            // Roll 90 puts the right edge at the bottom; yaw then turns what is left and right.
            const corners_after r = run(source, {rotate_3d{.yaw = 180, .roll = 90, .perspective = 0}});
            CHECK(at_place(r(0, 0), 4.0f, -4.0f));
            // Yaw 90 sends the right edge 8 away and the left 8 nearer; pitch 90 then turns what
            // went away into down. The top-left corner, (-8, -4) from the pivot: yaw takes it 8
            // nearer, pitch 8 up. Pitch first, then yaw, would put it at (-4, 0).
            const corners_after yp = run(source, {rotate_3d{.pitch = 90, .yaw = 90, .perspective = 0}});
            CHECK(at_place(yp(0, 0), 8.0f, -4.0f, 1e-3f));
            CHECK(at_place(yp(4, 0), 8.0f, 12.0f, 1e-3f));
        }
        SUBCASE("about a pivot on the shape's box, not on the grid as laid") {
            // Box 16 x 16 from (0, -8): centre (8, 0). Roll 90 takes the bottom-right (16, 8),
            // (8, 8) from it, to (-8, 8) from it.
            const corners_after moved = run(source, {top_row_up, rotate_3d{.roll = 90}});
            CHECK(at_place(moved(4, 2), 0.0f, 8.0f));
        }
        SUBCASE("the eye and the shade are measured in the box's larger side") {
            // 8 x 16, tall: the larger side is 16, the eye 32 away, the pivot (4, 8). Yaw 60: the
            // right edge (x 4 from it) goes 4 sin 60 away.
            const corners_after r = run(source, {rotate_3d{.yaw = 60}}, {4, 2}, rect{0, 0, 8, 16});
            const float c = std::cos(std::numbers::pi_v <float> / 3.0f);
            const float s = std::sin(std::numbers::pi_v <float> / 3.0f);
            const float far_scale = 32.0f / (32.0f + 4.0f * s);
            CHECK(at_place(r(4, 0), 4.0f + 4.0f * c * far_scale, 8.0f - 8.0f * far_scale));
            // Yaw 90, no perspective: the right edge is 4 away, half of half the larger side.
            const corners_after shaded = run(source, {rotate_3d{.yaw = 90, .perspective = 0, .shade = 1}}, {4, 2},
                                             rect{0, 0, 8, 16});
            CHECK(shaded(4, 0).color == color{128, 128, 128, 255});
        }
        SUBCASE("nothing is drawn more than 100 times as large") {
            // Perspective 0.25 on 16 x 8: the eye is 4 away. Yaw 90 brings the left edge 8
            // nearer, past the eye: it is held at a hundredth of the eye's distance.
            const corners_after r = run(source, {rotate_3d{.yaw = 90, .perspective = 0.25f}});
            CHECK(r(0, 0).position.y == doctest::Approx(4.0f - 4.0f * 100.0f).epsilon(1e-4));
            CHECK(r(0, 2).position.y == doctest::Approx(4.0f + 4.0f * 100.0f).epsilon(1e-4));
        }
        SUBCASE("a perspective, a frequency or a speed far from 1 still draws") {
            // Worked out in double: a tiny eye does not round the nearest distance to 0, a vast
            // one does not overflow, nor does a wave's angle.
            CHECK_NOTHROW(run(source, {rotate_3d{.yaw = 60, .perspective = std::numeric_limits <float>::denorm_min()}}));
            CHECK_NOTHROW(run(source, {rotate_3d{.yaw = 60, .perspective = 3e38f}}));
            CHECK_NOTHROW(run(source, {wave_horizontal{.amplitude = 2, .frequency = 1e38f}}));
            CHECK_NOTHROW(run(source, {wave_vertical{.amplitude = 2, .frequency = -1e38f, .phase = 0.5f}}));
        }
        SUBCASE("shade darkens the corners that went away, by how far") {
            // Yaw 90, no perspective: a corner's distance is its x from the pivot; half the
            // larger side (8) away is darkened by all of shade.
            const corners_after r = run(source, {rotate_3d{.yaw = 90, .perspective = 0, .shade = 1}});
            CHECK(r(4, 0).color == color{0, 0, 0, 255});
            CHECK(r(3, 0).color == color{128, 128, 128, 255});
            CHECK(r(2, 0).color == color{255, 255, 255, 255});
            CHECK(r(0, 0).color == color{255, 255, 255, 255});
            const corners_after unshaded = run(source, {rotate_3d{.yaw = 90, .perspective = 0}});
            CHECK(unshaded(4, 0).color == color{255, 255, 255, 255});
            // Further away than half the larger side: black, no darker.
            const corners_after far = run(source, {rotate_3d{.yaw = 90, .pivot = anchor::top_left, .perspective = 0,
                                                             .shade = 1}});
            CHECK(far(4, 0).color == color{0, 0, 0, 255});   // 16 away
            CHECK(far(2, 0).color == color{0, 0, 0, 255});   // 8 away
            CHECK(far(1, 0).color == color{128, 128, 128, 255});
        }
        SUBCASE("pixels: turned half round it is the picture mirrored; shaded, its far side is darker") {
            // On cells whose corners land on whole pixels, as the software renderer cuts them.
            const texture square = picture_texture({4, 4});
            CHECK(same_frames(
                drawn([&] {
                    draw_mesh(rect{8, 8, 16, 16}, square, {rotate_3d{.yaw = 180, .perspective = 0}}, {.grid = {4, 4}});
                }),
                drawn([&] { draw_texture(square, rect{8, 8, 16, 16}, {.flip = flip_mode::horizontal}); })));
            CHECK(same_frames(
                drawn([&] {
                    draw_mesh(rect{8, 8, 16, 16}, square, {rotate_3d{.pitch = 180, .perspective = 0}}, {.grid = {4, 4}});
                }),
                drawn([&] { draw_texture(square, rect{8, 8, 16, 16}, {.flip = flip_mode::vertical}); })));
            const image shaded = drawn([&] {
                draw_mesh(rect{0, 8, 32, 16}, square, {rotate_3d{.yaw = 60, .perspective = 0, .shade = 1}});
            });
            const image plain = drawn([&] {
                draw_mesh(rect{0, 8, 32, 16}, square, {rotate_3d{.yaw = 60, .perspective = 0}});
            });
            // Yaw 60 without perspective: x from 8 to 24. The left half came nearer: as it was.
            CHECK(same_rgb(at(shaded, 10, 16), at(plain, 10, 16)));
            CHECK(at(shaded, 22, 16).r < at(plain, 22, 16).r);
            CHECK(!lit(plain, 6, 16));
            CHECK(lit(plain, 9, 16));
        }
    }

    TEST_CASE("advance moves the waves' phase and rotate_3d's angles, kept within a turn") {
        wave_horizontal h{.speed = 0.5f};
        h.advance(1s);
        CHECK(h.phase == doctest::Approx(0.5f));
        h.advance(1500ms);
        CHECK(h.phase == doctest::Approx(0.25f));
        wave_vertical v{.phase = 0.25f, .speed = -1.0f};
        v.advance(500ms);
        CHECK(v.phase == doctest::Approx(0.75f));
        rotate_3d r{.pitch_speed = 10, .yaw_speed = 90, .roll_speed = -30};
        r.advance(5s);
        CHECK(r.yaw == doctest::Approx(90.0f));
        CHECK(r.pitch == doctest::Approx(50.0f));
        CHECK(r.roll == doctest::Approx(210.0f));
        // Advanced for a day, in 3600 steps of 24 seconds, the phase stays within one wave.
        wave_horizontal day{.speed = 0.37f};
        for (int i = 0; i < 60 * 60; ++i) {
            day.advance(std::chrono::duration <float>(24.0f));
        }
        CHECK(day.phase >= 0.0f);
        CHECK(day.phase < 1.0f);
        // A step just below 0 stays below a whole turn; a vast one stays within it.
        wave_vertical back{.speed = -1e-9f};
        back.advance(1s);
        CHECK(back.phase >= 0.0f);
        CHECK(back.phase < 1.0f);
        rotate_3d creep{.yaw_speed = -1e-6f};
        creep.advance(1s);
        CHECK(creep.yaw >= 0.0f);
        CHECK(creep.yaw < 360.0f);
        wave_horizontal vast{.speed = 3e38f};
        vast.advance(10s);
        CHECK(vast.phase >= 0.0f);
        CHECK(vast.phase < 1.0f);
        rotate_3d spin{.yaw_speed = 3e38f};   // 3e39 degrees: past what a float holds
        spin.advance(10s);
        CHECK(spin.yaw == doctest::Approx(std::fmod(static_cast <double>(3e38f) * 10.0, 360.0)));
        // advance() takes any std::chrono duration.
        rotate_3d turn{.yaw_speed = 90};
        turn.advance(250ms);
        CHECK(turn.yaw == doctest::Approx(22.5f));
    }

    TEST_CASE("an effect is a value: a copy in the list stands still, std::ref follows the scene's") {
        test::test_application app("mesh_effects values");
        const texture source = picture_texture({4, 2});
        wave_horizontal wave{.amplitude = 2, .phase = 0.25f};
        const std::vector <mesh_effect> copied{wave};
        const std::vector <mesh_effect> referred{std::ref(wave)};
        wave.amplitude = 4;
        corners_after a;
        corners_after b;
        const auto record = [](corners_after& into) {
            return [&into](mesh_grid& g) {
                into.cols = g.cols();
                into.corners.assign(g.corners().begin(), g.corners().end());
            };
        };
        const target t;
        draw_mesh(rect{0, 0, 16, 8}, source, {copied[0], record(a)}, {.grid = {4, 2}});
        draw_mesh(rect{0, 0, 16, 8}, source, {referred[0], record(b)}, {.grid = {4, 2}});
        CHECK(at_place(a(0, 0), 2.0f, 0.0f));
        CHECK(at_place(b(0, 0), 4.0f, 0.0f));
    }

    TEST_CASE("what the effects refuse") {
        test::test_application app("mesh_effects errors");
        const texture source = picture_texture({4, 2});
        const target t;
        constexpr float nan = std::numeric_limits <float>::quiet_NaN();
        constexpr float inf = std::numeric_limits <float>::infinity();
        const auto draw = [&](const mesh_effect& e) { draw_mesh(rect{0, 0, 16, 8}, source, {e}); };

        CHECK_THROWS_WITH(draw(wave_horizontal{.amplitude = nan}), doctest::Contains("wave_horizontal"));
        CHECK_THROWS_WITH(draw(wave_vertical{.phase = inf}), doctest::Contains("wave_vertical"));
        CHECK_THROWS_WITH(draw(skew_horizontal{.angle = 90}), doctest::Contains("skew_horizontal"));
        CHECK_THROWS_WITH(draw(wave_horizontal{.frequency = nan}), doctest::Contains("wave_horizontal"));
        CHECK_THROWS_WITH(draw(skew_vertical{.angle = -90}), doctest::Contains("skew_vertical"));
        CHECK_THROWS_WITH(draw(skew_vertical{.angle = nan}), doctest::Contains("skew_vertical"));
        CHECK_NOTHROW(draw(skew_horizontal{.angle = 89}));
        CHECK_THROWS_WITH(draw(perspective{.top = inf}), doctest::Contains("perspective"));
        CHECK_THROWS_WITH(draw(perspective{.bottom = nan}), doctest::Contains("perspective"));
        CHECK_THROWS_WITH(draw(pinch_punch{.radius = -0.1f}), doctest::Contains("pinch_punch"));
        CHECK_THROWS_WITH(draw(pinch_punch{.centre = anchor::fraction(nan, 0.5f)}), doctest::Contains("pinch_punch"));
        CHECK_THROWS_WITH(draw(pinch_punch{.amount = inf}), doctest::Contains("pinch_punch"));
        CHECK_THROWS_WITH(draw(rotate_3d{.yaw = nan}), doctest::Contains("rotate_3d"));
        CHECK_THROWS_WITH(draw(rotate_3d{.pitch = nan}), doctest::Contains("rotate_3d"));
        CHECK_THROWS_WITH(draw(rotate_3d{.roll = inf}), doctest::Contains("rotate_3d"));
        CHECK_THROWS_WITH(draw(rotate_3d{.pivot = anchor::pixel(inf, 0)}), doctest::Contains("rotate_3d"));
        CHECK_THROWS_WITH(draw(rotate_3d{.perspective = -1}), doctest::Contains("rotate_3d: perspective"));
        CHECK_THROWS_WITH(draw(rotate_3d{.perspective = inf}), doctest::Contains("rotate_3d: perspective"));
        CHECK_THROWS_WITH(draw(rotate_3d{.shade = 1.5f}), doctest::Contains("rotate_3d: shade"));
        CHECK_THROWS_WITH(draw(rotate_3d{.shade = nan}), doctest::Contains("rotate_3d: shade"));
        CHECK_NOTHROW(draw(rotate_3d{.yaw = 89.9f, .shade = 1}));

        // advance() refuses a speed or a step that is not finite, and leaves the effect as it was.
        wave_horizontal h{.phase = 0.25f, .speed = nan};
        CHECK_THROWS_WITH(h.advance(1s), doctest::Contains("wave_horizontal::advance"));
        CHECK(h.phase == 0.25f);
        wave_vertical v{.speed = 1};
        CHECK_THROWS_WITH(v.advance(std::chrono::duration <float>(inf)), doctest::Contains("wave_vertical::advance"));
        rotate_3d r{.yaw = 10, .roll_speed = inf};
        CHECK_THROWS_WITH(r.advance(1s), doctest::Contains("rotate_3d::advance"));
        CHECK(r.yaw == 10.0f);
    }

    TEST_CASE("the seam: the default grid is the fewest cells with which a turned picture strays under half a pixel") {
        // Each triangle shows the picture affinely; the true turn is projective. Inside each
        // triangle, the point drawn is compared with where the true projection puts the point
        // of the picture shown there, in render pixels: what shows as a bend along a cell's
        // diagonal. A 128-pixel picture turned any way -- pitch and yaw 0 to 85 degrees, roll 0
        // to 90 -- at the default perspective. The default grid strays under half a pixel; one
        // cell fewer each way, over it.
        test::test_application app("mesh_effects seam");
        const texture source = picture_texture({4, 4});

        const auto worst = [&](grid_size grid, const rotate_3d& turn) {
            std::vector <vertex> corners;
            int cols = 0;
            const target t;
            draw_mesh(rect{0, 0, 128, 128}, source, {turn, [&](mesh_grid& g) {
                cols = g.cols();
                corners.assign(g.corners().begin(), g.corners().end());
            }}, {.grid = grid});
            // The true projection maps the picture's square onto the quadrilateral of the
            // grid's outer corners: the homography from the picture to the screen through those
            // four.
            const auto corner = [&](int col, int row) -> const vertex& {
                return corners[static_cast <std::size_t>(row * (cols + 1) + col)];
            };
            const std::array <const vertex*, 4> outer{&corner(0, 0), &corner(grid.cols, 0),
                                                      &corner(grid.cols, grid.rows), &corner(0, grid.rows)};
            // Solve for h (8 unknowns): x = (h0 u + h1 v + h2) / (h6 u + h7 v + 1), y likewise.
            std::array <std::array <double, 9>, 8> m{};
            for (std::size_t i = 0; i < 4; ++i) {
                const double x = outer[i]->position.x;
                const double y = outer[i]->position.y;
                const double u = outer[i]->uv.u;
                const double v = outer[i]->uv.v;
                m[2 * i] = {u, v, 1, 0, 0, 0, -x * u, -x * v, x};
                m[2 * i + 1] = {0, 0, 0, u, v, 1, -y * u, -y * v, y};
            }
            for (std::size_t c = 0; c < 8; ++c) {
                std::size_t pivot = c;
                for (std::size_t r = c + 1; r < 8; ++r) {
                    if (std::abs(m[r][c]) > std::abs(m[pivot][c])) {
                        pivot = r;
                    }
                }
                std::swap(m[c], m[pivot]);
                for (std::size_t r = 0; r < 8; ++r) {
                    if (r != c) {
                        const double f = m[r][c] / m[c][c];
                        for (std::size_t k = c; k < 9; ++k) {
                            m[r][k] -= f * m[c][k];
                        }
                    }
                }
            }
            std::array <double, 8> h{};
            for (std::size_t c = 0; c < 8; ++c) {
                h[c] = m[c][8] / m[c][c];
            }
            double most = 0.0;
            const auto check = [&](const vertex& a, const vertex& b, const vertex& c) {
                for (int i = 0; i <= 8; ++i) {
                    for (int j = 0; i + j <= 8; ++j) {
                        const double wa = i / 8.0;
                        const double wb = j / 8.0;
                        const double wc = 1.0 - wa - wb;
                        const double x = wa * a.position.x + wb * b.position.x + wc * c.position.x;
                        const double y = wa * a.position.y + wb * b.position.y + wc * c.position.y;
                        const double u = wa * a.uv.u + wb * b.uv.u + wc * c.uv.u;
                        const double v = wa * a.uv.v + wb * b.uv.v + wc * c.uv.v;
                        const double d = h[6] * u + h[7] * v + 1.0;
                        const double tx = (h[0] * u + h[1] * v + h[2]) / d;
                        const double ty = (h[3] * u + h[4] * v + h[5]) / d;
                        most = std::max(most, std::hypot(x - tx, y - ty));
                    }
                }
            };
            for (int row = 0; row < grid.rows; ++row) {
                for (int col = 0; col < grid.cols; ++col) {
                    check(corner(col, row), corner(col + 1, row), corner(col + 1, row + 1));
                    check(corner(col, row), corner(col + 1, row + 1), corner(col, row + 1));
                }
            }
            return most;
        };

        const grid_size fine = mesh_params{}.grid;
        const grid_size coarser{fine.cols - 1, fine.rows - 1};
        double default_worst = 0.0;
        double coarser_worst = 0.0;
        for (int pitch = 0; pitch < 90; pitch += 5) {
            for (int yaw = 0; yaw < 90; yaw += 5) {
                for (int roll = 0; roll <= 90; roll += 15) {
                    const rotate_3d turn{.pitch = static_cast <float>(pitch), .yaw = static_cast <float>(yaw),
                                         .roll = static_cast <float>(roll)};
                    default_worst = std::max(default_worst, worst(fine, turn));
                    coarser_worst = std::max(coarser_worst, worst(coarser, turn));
                }
            }
        }
        INFO("default grid: " << default_worst << " px; one cell fewer each way: " << coarser_worst << " px");
        CHECK(default_worst < 0.5);
        CHECK(coarser_worst > 0.5);
    }
}
