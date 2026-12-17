//
// draw_mesh (painter.md §2.18, R60): a picture or a texture drawn through a grid of vertices that
// effects change. Pixels are read back from an offscreen target; what the effects are given is
// recorded by an effect added last.
//
// The software renderer the tests run on turns an axis-aligned textured quad into a plain copy
// while the address mode is clamp, and cuts vertices to whole pixels: shapes beyond a texture's
// edge are tested on a shape that is not a rectangle, and positions are kept whole.
//
#include <doctest/doctest.h>

#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/image/image_bank.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/painter/draw_mesh.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"
#include "video/painter/mesh_clamp.hh"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <random>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    constexpr int target_size = 32;

    // Every pixel of a test picture has a colour of its own: red from the column, green from
    // the row.
    color pixel_of(int x, int y) {
        return color{static_cast <std::uint8_t>(40 + 50 * x), static_cast <std::uint8_t>(40 + 50 * y), 200, 255};
    }

    image picture_image(dim size) {
        auto b = rgba_image_builder(size);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, pixel_of(x, y));
            }
        }
        return std::move(b).build();
    }

    // One colour over a whole picture: a neighbour on the atlas page that must never show.
    image plain_image(dim size, color c) {
        auto b = rgba_image_builder(size);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, c);
            }
        }
        return std::move(b).build();
    }

    texture picture_texture(dim size) {
        auto t = texture::from_image(picture_image(size));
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

            [[nodiscard]] const texture& self() const noexcept { return m_texture; }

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

    bool blank(const image& frame) {
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                if (!same_rgb(at(frame, x, y), colors::black)) {
                    return false;
                }
            }
        }
        return true;
    }

    // No pixel of @p frame is @p c.
    bool never_shows(const image& frame, color c) {
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                if (same_rgb(at(frame, x, y), c)) {
                    return false;
                }
            }
        }
        return true;
    }

    // What an effect was given: the grid's size and its corners as they were when it ran.
    struct seen_grid {
        int calls{0};
        int cols{0};
        int rows{0};
        std::vector <vertex> corners;

        [[nodiscard]] mesh_effect recorder() {
            return [this](mesh_grid& g) {
                ++calls;
                cols = g.cols();
                rows = g.rows();
                corners.assign(g.corners().begin(), g.corners().end());
            };
        }

        [[nodiscard]] const vertex& corner(int col, int row) const {
            return corners.at(static_cast <std::size_t>(row * (cols + 1) + col));
        }
    };

    bool same_place(render_pos a, render_pos b) {
        return a.x == doctest::Approx(b.x) && a.y == doctest::Approx(b.y);
    }

    bool same_uv(uv_pos a, uv_pos b) {
        return a.u == doctest::Approx(b.u) && a.v == doctest::Approx(b.v);
    }

    // A 5 x 2 and a 2 x 5 picture packed between neighbours of one colour that must never show.
    constexpr color neighbour{255, 0, 255, 255};

    struct packed_picture {
        atlas pictures;
        atlas_address address; // 5 x 2
        atlas_address tall;    // 2 x 5
    };

    packed_picture register_packed() {
        image_bank bank;
        bank.entries.push_back({plain_image({3, 3}, neighbour), 0});
        bank.entries.push_back({picture_image({5, 2}), 1});
        bank.entries.push_back({plain_image({4, 2}, neighbour), 2});
        bank.entries.push_back({picture_image({2, 5}), 3});
        atlas pictures = atlas::create(build_atlas(bank), atlas_texture_format::rgba, texture_filter::nearest);
        const atlas_address address = pictures.address(1);
        const atlas_address tall = pictures.address(3);
        return {std::move(pictures), address, tall};
    }

    void nothing(mesh_grid&) {
    }
}

TEST_SUITE("neutrino::video::draw_mesh") {
    TEST_CASE("with no effects a mesh is draw_picture and draw_texture, stretched over its rectangle") {
        test::test_application app("draw_mesh no effects");
        const packed_picture packed = register_packed();
        const atlas_address picture = packed.address;
        const texture source = picture_texture({4, 2});

        CHECK(same_frames(drawn([&] { draw_picture(rect{4, 4, 20, 8}, picture); }),
                          drawn([&] { draw_mesh(rect{4, 4, 20, 8}, picture, {}); })));
        CHECK(same_frames(drawn([&] { draw_picture(rect{3, 5, 5, 2}, picture); }),
                          drawn([&] { draw_mesh(render_rect{3.0f, 5.0f, 5.0f, 2.0f}, picture, {}); })));
        CHECK(same_frames(drawn([&] { draw_texture(source, rect{2, 6, 16, 8}); }),
                          drawn([&] { draw_mesh(rect{2, 6, 16, 8}, source, {}); })));

        SUBCASE("an effect that changes nothing draws the same, on a grid of whole cells") {
            CHECK(same_frames(drawn([&] { draw_mesh(rect{4, 4, 20, 8}, picture, {}); }),
                              drawn([&] { draw_mesh(rect{4, 4, 20, 8}, picture, {nothing}, {.grid = {5, 2}}); })));
            CHECK(same_frames(drawn([&] { draw_mesh(rect{2, 6, 16, 8}, source, {}); }),
                              drawn([&] { draw_mesh(rect{2, 6, 16, 8}, source, {nothing}, {.grid = {4, 2}}); })));
        }
        SUBCASE("the span form and the list form draw the same") {
            const std::vector <mesh_effect> effects{nothing};
            CHECK(same_frames(drawn([&] { draw_mesh(rect{4, 4, 20, 8}, picture, effects, {.grid = {5, 2}}); }),
                              drawn([&] { draw_mesh(rect{4, 4, 20, 8}, picture, {nothing}, {.grid = {5, 2}}); })));
            CHECK(same_frames(
                drawn([&] { draw_mesh(render_rect{2.0f, 6.0f, 16.0f, 8.0f}, source, effects, {.grid = {4, 2}}); }),
                drawn([&] { draw_mesh(rect{2, 6, 16, 8}, source, {nothing}, {.grid = {4, 2}}); })));
        }
        SUBCASE("the tint multiplies the source, and is not left on it") {
            const image tinted = drawn([&] {
                draw_mesh(rect{4, 4, 20, 8}, picture, {}, {.tint = color{128, 255, 255, 255}});
            });
            const color c = pixel_of(1, 1);
            CHECK(same_rgb(at(tinted, 9, 9), color{static_cast <std::uint8_t>(c.r * 128 / 255), c.g, c.b, 255}, 1));
            const image after_picture = drawn([&] {
                draw_mesh(rect{0, 0, 20, 8}, picture, {}, {.tint = color{0, 0, 0, 128}});
                draw_picture(rect{4, 12, 20, 8}, picture);
            });
            CHECK(same_rgb(at(after_picture, 9, 17), c));
            const image after_texture = drawn([&] {
                draw_mesh(rect{0, 0, 16, 8}, source, {}, {.tint = color{0, 0, 0, 128}});
                draw_texture(source, rect{0, 12, 16, 8});
            });
            CHECK(same_rgb(at(after_texture, 5, 17), pixel_of(1, 1)));
        }
        SUBCASE("on a page or a texture whose width is not a power of two, a part included") {
            // Two pictures on a 22-pixel-wide page, the second at x = 13: its uv span, rebuilt
            // into pixels and cut to whole ones, would start a column early.
            image_bank bank;
            bank.entries.push_back({picture_image({10, 19}), 0});
            bank.entries.push_back({picture_image({8, 19}), 1});
            const atlas uploaded = atlas::create(build_atlas(bank), atlas_texture_format::rgba, texture_filter::nearest);
            const atlas_address second = uploaded.address(1);
            CHECK(same_frames(drawn([&] { draw_picture(rect{0, 0, 24, 30}, second); }),
                              drawn([&] { draw_mesh(rect{0, 0, 24, 30}, second, {}); })));
            const texture odd = picture_texture({23, 2});
            CHECK(same_frames(drawn([&] { draw_texture(odd, rect{0, 0, 27, 8}, {.src = rect{7, 0, 9, 2}}); }),
                              drawn([&] { draw_mesh(rect{0, 0, 27, 8}, odd, {}, {.source = rect{7, 0, 9, 2}}); })));
        }
    }

    TEST_CASE("the grid as an effect finds it: corners spread over the rectangle, the source across them") {
        test::test_application app("draw_mesh grid");
        const packed_picture packed = register_packed();
        const atlas_address picture = packed.address;
        const texture source = picture_texture({4, 2});
        const target t;
        seen_grid seen;
        const color tint{10, 20, 30, 40};

        draw_mesh(render_rect{2.0f, 3.0f, 12.0f, 8.0f}, picture, {seen.recorder()}, {.grid = {3, 2}, .tint = tint});
        CHECK(seen.calls == 1);
        CHECK(seen.cols == 3);
        CHECK(seen.rows == 2);
        REQUIRE(seen.corners.size() == 12);
        for (int row = 0; row <= 2; ++row) {
            for (int col = 0; col <= 3; ++col) {
                const vertex& v = seen.corner(col, row);
                CHECK(same_place(v.position, {2.0f + 4.0f * static_cast <float>(col),
                                              3.0f + 4.0f * static_cast <float>(row)}));
                CHECK(same_uv(v.uv, {static_cast <float>(col) / 3.0f, static_cast <float>(row) / 2.0f}));
                CHECK(v.color == tint);
            }
        }
        // The far corners exactly at the rectangle's far edges.
        CHECK(seen.corner(3, 2).position.x == 14.0f);
        CHECK(seen.corner(3, 2).position.y == 11.0f);
        CHECK(seen.corner(3, 2).uv.u == 1.0f);

        SUBCASE("the default grid") {
            draw_mesh(rect{0, 0, 16, 16}, source, {seen.recorder()});
            CHECK(seen.cols == mesh_params{}.grid.cols);
            CHECK(seen.rows == mesh_params{}.grid.rows);
            CHECK(seen.corners.size() == static_cast <std::size_t>((seen.cols + 1) * (seen.rows + 1)));
        }
        SUBCASE("a part of the source: its own pixels, the points across it") {
            draw_mesh(rect{0, 0, 8, 8}, picture, {seen.recorder()}, {.grid = {2, 1}, .source = rect{1, 1, 3, 1}});
            CHECK(same_uv(seen.corner(0, 0).uv, {0.2f, 0.5f}));
            CHECK(same_uv(seen.corner(1, 0).uv, {0.5f, 0.5f}));
            CHECK(same_uv(seen.corner(2, 1).uv, {0.8f, 1.0f}));
            draw_mesh(rect{0, 0, 8, 8}, source, {seen.recorder()}, {.grid = {1, 1}, .source = rect{2, 0, 2, 1}});
            CHECK(same_uv(seen.corner(0, 0).uv, {0.5f, 0.0f}));
            CHECK(same_uv(seen.corner(1, 1).uv, {1.0f, 0.5f}));
        }
        SUBCASE("the far corners show exactly the far edge of the part") {
            // 2/7 + (6/7 - 2/7) rounds below 6/7 in float: the last corner is not computed so.
            const texture seven = picture_texture({7, 1});
            draw_mesh(rect{0, 0, 9, 3}, seven, {seen.recorder()}, {.grid = {3, 1}, .source = rect{2, 0, 4, 1}});
            CHECK(seen.corner(0, 0).uv.u == 2.0f / 7.0f);
            CHECK(seen.corner(3, 1).uv.u == 6.0f / 7.0f);
            CHECK(seen.corner(3, 1).uv.v == 1.0f);
        }
        SUBCASE("place, at, corners and bounds") {
            bool ran = false;
            draw_mesh(rect{2, 3, 12, 8}, picture, {[&](mesh_grid& g) {
                ran = true;
                CHECK(same_uv(g.place(0, 0), {0.0f, 0.0f}));
                CHECK(same_uv(g.place(1, 1), {1.0f / 3.0f, 0.5f}));
                CHECK(same_uv(g.place(3, 2), {1.0f, 1.0f}));
                CHECK(&g.at(1, 2) == &g.corners()[2 * 4 + 1]);
                CHECK(g.bounds() == render_rect{2.0f, 3.0f, 12.0f, 8.0f});
                g.at(0, 0).position = {-5.0f, 1.0f};
                g.at(3, 2).position.x += 6.0f;
                CHECK(g.bounds() == render_rect{-5.0f, 1.0f, 25.0f, 10.0f});
                // place stays where the corner sits in the grid, whatever moved.
                CHECK(same_uv(g.place(0, 0), {0.0f, 0.0f}));
                const mesh_grid& seen_const = g;
                CHECK(&seen_const.at(3, 2) == &g.at(3, 2));
                CHECK(seen_const.corners().size() == 12);
                CHECK_THROWS((void) g.at(-1, 0));
                CHECK_THROWS((void) g.at(4, 0));
                CHECK_THROWS((void) g.at(0, 3));
                CHECK_THROWS((void) g.place(0, -1));
                CHECK_THROWS((void) seen_const.at(0, 3));
            }}, {.grid = {3, 2}});
            CHECK(ran);
        }
    }

    TEST_CASE("effects run in the order given, each on the whole grid") {
        test::test_application app("draw_mesh order");
        const texture source = picture_texture({4, 2});
        const target t;
        const auto shift = [](mesh_grid& g) {
            for (vertex& v : g.corners()) {
                v.position.x += 4.0f;
            }
        };
        const auto twice = [](mesh_grid& g) {
            for (vertex& v : g.corners()) {
                v.position.x *= 2.0f;
            }
        };
        seen_grid a;
        seen_grid b;
        draw_mesh(rect{2, 0, 4, 4}, source, {shift, twice, a.recorder()}, {.grid = {1, 1}});
        draw_mesh(rect{2, 0, 4, 4}, source, {twice, shift, b.recorder()}, {.grid = {1, 1}});
        CHECK(a.corner(0, 0).position.x == 12.0f);
        CHECK(b.corner(0, 0).position.x == 8.0f);
        CHECK(a.corner(1, 1).position.x == 20.0f);
        CHECK(b.corner(1, 1).position.x == 16.0f);

        SUBCASE("a game's effect may be an object, a function or a lambda") {
            struct darken {
                std::uint8_t by{2};
                void operator()(mesh_grid& g) const {
                    for (vertex& v : g.corners()) {
                        v.color.r = static_cast <std::uint8_t>(v.color.r / by);
                    }
                }
            };
            seen_grid seen;
            draw_mesh(rect{0, 0, 4, 4}, source, {darken{}, nothing, [](mesh_grid&) {}, seen.recorder()});
            CHECK(seen.corner(0, 0).color.r == 127);
        }
    }

    TEST_CASE("per_corner calls its rule for every corner, with where it sits in the grid") {
        test::test_application app("draw_mesh per_corner");
        const texture source = picture_texture({4, 2});
        const target t;
        std::vector <uv_pos> places;
        seen_grid seen;
        draw_mesh(rect{0, 0, 8, 4}, source, {per_corner([&](uv_pos place, vertex& c) {
            places.push_back(place);
            c.color.g = static_cast <std::uint8_t>(place.u * 100.0f);
            c.position.y += place.v * 3.0f;
        }), seen.recorder()}, {.grid = {2, 1}});
        REQUIRE(places.size() == 6);
        CHECK(same_uv(places[0], {0.0f, 0.0f}));
        CHECK(same_uv(places[1], {0.5f, 0.0f}));
        CHECK(same_uv(places[5], {1.0f, 1.0f}));
        CHECK(seen.corner(1, 0).color.g == 50);
        CHECK(seen.corner(2, 1).color.g == 100);
        CHECK(seen.corner(2, 1).position.y == 7.0f);
        CHECK_THROWS_WITH((void) per_corner({}), doctest::Contains("empty"));
    }

    TEST_CASE("a part of the source is drawn over the rectangle") {
        test::test_application app("draw_mesh part");
        const packed_picture packed = register_packed();
        const atlas_address picture = packed.address;
        const texture source = picture_texture({4, 2});

        // Columns 2 and 3 of the picture's two rows, each pixel 4 x 4.
        const image part = drawn([&] { draw_mesh(rect{8, 8, 8, 8}, picture, {}, {.source = rect{2, 0, 2, 2}}); });
        for (int y = 0; y < 2; ++y) {
            for (int x = 0; x < 2; ++x) {
                CHECK(same_rgb(at(part, 9 + 4 * x, 9 + 4 * y), pixel_of(2 + x, y)));
            }
        }
        const image texture_part = drawn([&] {
            draw_mesh(rect{8, 8, 4, 4}, source, {nothing}, {.grid = {2, 2}, .source = rect{1, 1, 2, 1}});
        });
        CHECK(same_rgb(at(texture_part, 9, 9), pixel_of(1, 1)));
        CHECK(same_rgb(at(texture_part, 11, 11), pixel_of(2, 1)));
        CHECK(same_frames(texture_part,
                          drawn([&] { draw_texture(source, rect{8, 8, 4, 4}, {.src = rect{1, 1, 2, 1}}); })));
    }

    TEST_CASE("a picture is clamped per pixel: an effect reaching past its edge stretches the edge pixels") {
        test::test_application app("draw_mesh picture clamp");
        const packed_picture packed = register_packed();
        const atlas_address picture = packed.address;
        const auto slide = [](float du, float dv) {
            return [du, dv](mesh_grid& g) {
                for (vertex& v : g.corners()) {
                    v.uv.u += du;
                    v.uv.v += dv;
                }
            };
        };

        // One cell over 20 x 8, the points slid two pixels right: columns 2, 3 and 4 of the
        // picture, then its last column for the rest -- not the picture squeezed into the cell.
        const image right = drawn([&] { draw_mesh(rect{0, 0, 20, 8}, picture, {slide(0.4f, 0.0f)}, {.grid = {1, 1}}); });
        for (int y : {1, 6}) {
            const int row = y / 4;
            CHECK(same_rgb(at(right, 1, y), pixel_of(2, row)));
            CHECK(same_rgb(at(right, 6, y), pixel_of(3, row)));
            CHECK(same_rgb(at(right, 10, y), pixel_of(4, row)));
            CHECK(same_rgb(at(right, 14, y), pixel_of(4, row)));
            CHECK(same_rgb(at(right, 19, y), pixel_of(4, row)));
        }
        CHECK(never_shows(right, neighbour));

        const image left = drawn([&] { draw_mesh(rect{0, 0, 20, 8}, picture, {slide(-0.4f, 0.0f)}, {.grid = {1, 1}}); });
        for (int y : {1, 6}) {
            const int row = y / 4;
            CHECK(same_rgb(at(left, 1, y), pixel_of(0, row)));
            CHECK(same_rgb(at(left, 6, y), pixel_of(0, row)));
            CHECK(same_rgb(at(left, 9, y), pixel_of(0, row)));
            CHECK(same_rgb(at(left, 13, y), pixel_of(1, row)));
            CHECK(same_rgb(at(left, 19, y), pixel_of(2, row)));
        }
        CHECK(never_shows(left, neighbour));

        SUBCASE("down and up: rows 2, 3 and 4, then the last row; or the first row, then rows 1 and 2") {
            const packed_picture packed = register_packed();
            const atlas_address tall = packed.tall;
            // 2 x 5 over 8 x 20: each pixel of the picture 4 x 4.
            const image down = drawn([&] { draw_mesh(rect{0, 0, 8, 20}, tall, {slide(0.0f, 0.4f)}, {.grid = {1, 1}}); });
            for (int x : {1, 6}) {
                const int col = x / 4;
                CHECK(same_rgb(at(down, x, 1), pixel_of(col, 2)));
                CHECK(same_rgb(at(down, x, 6), pixel_of(col, 3)));
                CHECK(same_rgb(at(down, x, 10), pixel_of(col, 4)));
                CHECK(same_rgb(at(down, x, 14), pixel_of(col, 4)));
                CHECK(same_rgb(at(down, x, 19), pixel_of(col, 4)));
            }
            CHECK(never_shows(down, neighbour));
            const image up = drawn([&] { draw_mesh(rect{0, 0, 8, 20}, tall, {slide(0.0f, -0.4f)}, {.grid = {1, 1}}); });
            for (int x : {1, 6}) {
                const int col = x / 4;
                CHECK(same_rgb(at(up, x, 1), pixel_of(col, 0)));
                CHECK(same_rgb(at(up, x, 6), pixel_of(col, 0)));
                CHECK(same_rgb(at(up, x, 9), pixel_of(col, 0)));
                CHECK(same_rgb(at(up, x, 13), pixel_of(col, 1)));
                CHECK(same_rgb(at(up, x, 19), pixel_of(col, 2)));
            }
            CHECK(never_shows(up, neighbour));
        }
        SUBCASE("past every edge at once") {
            const auto grow = [](mesh_grid& g) {
                for (vertex& v : g.corners()) {
                    v.uv = {(v.uv.u - 0.5f) * 3.0f + 0.5f, (v.uv.v - 0.5f) * 3.0f + 0.5f};
                }
            };
            const image beyond = drawn([&] { draw_mesh(rect{0, 0, 30, 30}, picture, {grow}, {.grid = {2, 3}}); });
            CHECK(never_shows(beyond, neighbour));
            CHECK(same_rgb(at(beyond, 1, 1), pixel_of(0, 0)));
            CHECK(same_rgb(at(beyond, 28, 28), pixel_of(4, 1)));
            // Inside a cell that crosses two edges: u -0.15 here, column 0 (the corners' clamp
            // would squeeze it to u 0.28, column 1).
            CHECK(same_rgb(at(beyond, 8, 5), pixel_of(0, 0)));
        }
        SUBCASE("the cut opens no crack between cells") {
            // A grid whose cells cross the edges at different places, on the black target: every
            // pixel inside the rectangle is the picture's.
            const image frame = drawn([&] {
                draw_mesh(rect{0, 0, 30, 24}, picture, {[](mesh_grid& g) {
                    for (vertex& v : g.corners()) {
                        v.uv.u = v.uv.u * 1.7f - 0.35f + 0.1f * v.uv.v;
                        v.uv.v = v.uv.v * 1.3f - 0.15f;
                    }
                }}, {.grid = {7, 5}});
            });
            std::string gaps;
            for (int y = 0; y < 24; ++y) {
                for (int x = 0; x < 30; ++x) {
                    if (same_rgb(at(frame, x, y), colors::black)) {
                        gaps += " (" + std::to_string(x) + "," + std::to_string(y) + ")";
                    }
                }
            }
            INFO(gaps);
            CHECK(gaps.empty());
            CHECK(never_shows(frame, neighbour));
        }
    }

    TEST_CASE("the cut along a picture's edges: pieces meet exactly, points far out are cut into finite pieces") {
        using detail::drawing::clamp_to_picture;
        const auto within = [](const std::vector <vertex>& corners, const std::vector <int>& indices) {
            return std::ranges::all_of(indices, [&](int k) {
                const uv_pos uv = corners[static_cast <std::size_t>(k)].uv;
                return uv.u >= 0.0f && uv.u <= 1.0f && uv.v >= 0.0f && uv.v <= 1.0f;
            });
        };
        // The edges a -> b of the triangles with no b -> a, bit for bit, leaving out those on
        // the rim. Pieces that meet exactly pair every inner edge; an edge cut at different
        // points from its two sides leaves both halves unpaired.
        using bits = std::pair <std::uint32_t, std::uint32_t>;
        const auto unpaired = [](const std::vector <vertex>& corners, const std::vector <int>& indices,
                                 const std::function <bool(render_pos, render_pos)>& on_rim) {
            const auto key = [&](int k) {
                const render_pos p = corners[static_cast <std::size_t>(k)].position;
                return bits{std::bit_cast <std::uint32_t>(p.x), std::bit_cast <std::uint32_t>(p.y)};
            };
            const auto pos = [&](int k) { return corners[static_cast <std::size_t>(k)].position; };
            std::map <std::pair <bits, bits>, int> edges;
            for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
                for (std::size_t e = 0; e < 3; ++e) {
                    const int a = indices[i + e];
                    const int b = indices[i + (e + 1) % 3];
                    if (key(a) != key(b)) {
                        ++edges[{key(a), key(b)}];
                    }
                }
            }
            int count = 0;
            for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
                for (std::size_t e = 0; e < 3; ++e) {
                    const int a = indices[i + e];
                    const int b = indices[i + (e + 1) % 3];
                    if (key(a) != key(b) && !on_rim(pos(a), pos(b)) && !edges.contains({key(b), key(a)})) {
                        ++count;
                    }
                }
            }
            return count;
        };

        SUBCASE("random grids: every inner edge of every piece has its twin") {
            // A regular grid of 6 x 5 cells, inner corners moved, points scattered past the
            // picture -- every other round mostly within it, so cut triangles meet kept ones.
            std::mt19937 random(20261215);
            std::uniform_real_distribution <float> wide(-1.5f, 2.5f);
            std::uniform_real_distribution <float> narrow(-0.15f, 1.15f);
            std::uniform_real_distribution <float> nudge(-0.4f, 0.4f);
            constexpr int cols = 6;
            constexpr int rows = 5;
            const auto on_rim = [](render_pos p, render_pos q) {
                const auto same = [](float s, float t, float edge) { return s == edge && t == edge; };
                return same(p.x, q.x, 0.0f) || same(p.x, q.x, 10.0f * cols) || same(p.y, q.y, 0.0f)
                       || same(p.y, q.y, 10.0f * rows);
            };
            for (int round = 0; round < 400; ++round) {
                auto& spread = round % 2 == 0 ? wide : narrow;
                std::vector <vertex> corners;
                for (int row = 0; row <= rows; ++row) {
                    for (int col = 0; col <= cols; ++col) {
                        const bool inner = col > 0 && col < cols && row > 0 && row < rows;
                        const float x = static_cast <float>(col) * 10.0f + (inner ? nudge(random) * 10.0f : 0.0f);
                        const float y = static_cast <float>(row) * 10.0f + (inner ? nudge(random) * 10.0f : 0.0f);
                        corners.push_back(vertex{{x, y}, colors::white, {spread(random), spread(random)}});
                    }
                }
                std::vector <int> indices;
                for (int row = 0; row < rows; ++row) {
                    for (int col = 0; col < cols; ++col) {
                        const int tl = row * (cols + 1) + col;
                        indices.insert(indices.end(), {tl, tl + 1, tl + cols + 2, tl, tl + cols + 2, tl + cols + 1});
                    }
                }
                clamp_to_picture(corners, indices);
                REQUIRE(indices.size() % 3 == 0);
                CHECK(within(corners, indices));
                CHECK(unpaired(corners, indices, on_rim) == 0);
            }
        }
        SUBCASE("an edge whose crossing differs in its last bit from its two ends is cut at one point") {
            // From a, the edge a-b crosses u = 0 at x 0x1.0df53ep-15; from b, at 0x1.0df54p-15.
            // The triangles a, b, c and b, a, d share it, each going its own way.
            const vertex a{{-0x1.f65f68p+8f, 0x1.f3a198p+8f}, colors::white, {-0x1.4dcf6ap-6f, 0x1.eeaff8p-2f}};
            const vertex b{{0x1.2089bap+13f, 0x1.112348p+3f}, colors::white, {0x1.7f72b6p-2f, 0.5f}};
            const vertex c{{0.0f, 2000.0f}, colors::white, {0.5f, 0.5f}};
            const vertex d{{0.0f, -2000.0f}, colors::white, {0.5f, 0.5f}};
            std::vector <vertex> corners{a, b, c, d};
            std::vector <int> indices{0, 1, 2, 1, 0, 3};
            clamp_to_picture(corners, indices);
            CHECK(within(corners, indices));
            // The rim: the four outer sides, b-c, c-a, a-d, d-b.
            const auto on_rim = [&](render_pos p, render_pos q) {
                const auto on_side = [](render_pos s, render_pos t, render_pos x) {
                    const double cross = (static_cast <double>(t.x) - s.x) * (static_cast <double>(x.y) - s.y)
                                         - (static_cast <double>(t.y) - s.y) * (static_cast <double>(x.x) - s.x);
                    const double length = std::hypot(static_cast <double>(t.x) - s.x, static_cast <double>(t.y) - s.y);
                    return std::abs(cross) / length < 1e-3;
                };
                const std::array <std::pair <render_pos, render_pos>, 4> sides{
                    {{b.position, c.position}, {c.position, a.position}, {a.position, d.position},
                     {d.position, b.position}}};
                return std::ranges::any_of(sides, [&](const auto& side) {
                    return on_side(side.first, side.second, p) && on_side(side.first, side.second, q);
                });
            };
            CHECK(unpaired(corners, indices, on_rim) == 0);
        }
        SUBCASE("points near the largest floats are cut into finite pieces") {
            std::vector <vertex> corners{
                vertex{{0.0f, 0.0f}, colors::white, {-3e38f, -3e38f}},
                vertex{{10.0f, 0.0f}, colors::white, {3e38f, 3e38f}},
                vertex{{0.0f, 10.0f}, colors::white, {0.5f, 0.5f}},
                vertex{{-3.385f, 27.69f}, colors::white, {0.328f, -0.141f}},
                vertex{{4.946f, 0.743f}, colors::white, {1e20f, 3e38f}},
                vertex{{25.43f, -10.63f}, colors::white, {-0.348f, 2.574f}},
                // A piece of 8 corners: its u crossings' v rounded far off.
                vertex{{-0x1.7aa666p+6f, 0x1.1a8734p+6f}, colors::white, {0x1p-1f, -0x1.005198p+1f}},
                vertex{{-0x1.36b8bep+6f, -0x1.6c3f8cp+5f}, colors::white, {-0x1.93e594p+99f, 0x1.4b04eap+126f}},
                vertex{{-0x1.bf07ep+3f, 0x1.830958p+4f}, colors::white, {0x1.9b7f68p+0f, 0x1.59271cp+1f}}};
            std::vector <int> indices{0, 1, 2, 3, 4, 5, 6, 7, 8};
            clamp_to_picture(corners, indices);
            CHECK(within(corners, indices));
            for (const int k : indices) {
                const vertex& v = corners[static_cast <std::size_t>(k)];
                CHECK(std::isfinite(v.position.x));
                CHECK(std::isfinite(v.position.y));
            }
        }
    }

    static_assert(!std::is_copy_constructible_v <mesh_grid>);
    static_assert(!std::is_copy_assignable_v <mesh_grid>);
    static_assert(!std::is_move_constructible_v <mesh_grid>);

    TEST_CASE("a texture follows its wrap beyond its edges") {
        test::test_application app("draw_mesh texture wrap");
        const texture source = picture_texture({2, 2});
        // One cell over 16 x 16, the points slid half the texture right; the bottom-left corner
        // moved, so the renderer draws triangles rather than a copy. Along the top row the top-right
        // triangle shows u = 0.5 + x / 16.
        const mesh_effect slide = [](mesh_grid& g) {
            for (vertex& v : g.corners()) {
                v.uv.u += 0.5f;
            }
            g.at(0, 1).position.x -= 1.0f;
        };
        const image clamped = drawn([&] { draw_mesh(rect{0, 0, 16, 16}, source, {slide}, {.grid = {1, 1}}); });
        CHECK(same_rgb(at(clamped, 6, 1), pixel_of(1, 0)));
        CHECK(same_rgb(at(clamped, 12, 1), pixel_of(1, 0)));
        const image repeated = drawn([&] {
            draw_mesh(rect{0, 0, 16, 16}, source, {slide}, {.grid = {1, 1}, .wrap = uv_wrap::repeat});
        });
        CHECK(same_rgb(at(repeated, 6, 1), pixel_of(1, 0)));
        CHECK(same_rgb(at(repeated, 12, 1), pixel_of(0, 0)));
    }

    TEST_CASE("a mesh with effects is drawn as triangles: cells at fractional places meet, no tint is left") {
        test::test_application app("draw_mesh triangles");
        const texture source = picture_texture({4, 2});
        // Cells 30 / 7 by 24 / 5 pixels: a copy per cell would leave a pixel between them.
        const image frame = drawn([&] { draw_mesh(rect{0, 0, 30, 24}, source, {nothing}, {.grid = {7, 5}}); });
        std::string gaps;
        for (int y = 0; y < 24; ++y) {
            for (int x = 0; x < 30; ++x) {
                if (same_rgb(at(frame, x, y), colors::black)) {
                    gaps += " (" + std::to_string(x) + "," + std::to_string(y) + ")";
                }
            }
        }
        INFO(gaps);
        CHECK(gaps.empty());

        // A tinted mesh of axis-aligned cells, then the texture drawn plain: it is not tinted.
        const image after = drawn([&] {
            draw_mesh(rect{0, 0, 8, 4}, source, {nothing}, {.grid = {2, 1}, .tint = color{0, 0, 0, 255}});
            draw_texture(source, rect{8, 8, 4, 2});
        });
        CHECK(same_rgb(at(after, 9, 9), pixel_of(1, 1)));
    }

    TEST_CASE("what draw_mesh refuses, and what it skips") {
        test::test_application app("draw_mesh errors");
        const packed_picture packed = register_packed();
        const atlas_address picture = packed.address;
        const texture source = picture_texture({4, 2});
        const atlas_address none{atlas_id{}, 0};
        constexpr float nan = std::numeric_limits <float>::quiet_NaN();
        const target t;

        SUBCASE("a grid of 1 to 256 cells each way") {
            CHECK_THROWS_WITH(draw_mesh(rect{0, 0, 8, 8}, source, {nothing}, {.grid = {0, 4}}),
                              doctest::Contains("1 to 256"));
            CHECK_THROWS(draw_mesh(rect{0, 0, 8, 8}, source, {nothing}, {.grid = {4, 0}}));
            CHECK_THROWS(draw_mesh(rect{0, 0, 8, 8}, source, {nothing}, {.grid = {257, 1}}));
            CHECK_THROWS(draw_mesh(rect{0, 0, 8, 8}, picture, {nothing}, {.grid = {1, -1}}));
            // Checked with no effects too, and for an invalid address.
            CHECK_THROWS(draw_mesh(rect{0, 0, 8, 8}, source, {}, {.grid = {0, 0}}));
            CHECK_THROWS(draw_mesh(rect{0, 0, 8, 8}, none, {}, {.grid = {0, 0}}));
            CHECK_NOTHROW(draw_mesh(rect{0, 0, 8, 8}, source, {nothing}, {.grid = {256, 1}}));
            CHECK_NOTHROW(draw_mesh(rect{0, 0, 8, 8}, picture, {nothing}, {.grid = {1, 256}}));
        }
        SUBCASE("an empty effect") {
            CHECK_THROWS_WITH(draw_mesh(rect{0, 0, 8, 8}, source, {mesh_effect{}}), doctest::Contains("empty"));
            CHECK_THROWS(draw_mesh(rect{0, 0, 8, 8}, none, {nothing, mesh_effect{}}));
        }
        SUBCASE("a corner that is not finite after the effects") {
            CHECK_THROWS_WITH(draw_mesh(rect{0, 0, 8, 8}, source, {[](mesh_grid& g) { g.at(1, 1).position.x = nan; }}),
                              doctest::Contains("draw_mesh: a corner is not finite"));
            // An infinite point would be clamped to the picture's edge: it fails before.
            CHECK_THROWS_WITH(draw_mesh(rect{0, 0, 8, 8}, picture, {[](mesh_grid& g) {
                                  g.at(0, 1).uv.v = std::numeric_limits <float>::infinity();
                              }}), doctest::Contains("draw_mesh: a corner is not finite"));
        }
        SUBCASE("a source part outside the source, or with no area") {
            CHECK_THROWS_WITH(draw_mesh(rect{0, 0, 8, 8}, picture, {}, {.source = rect{3, 0, 3, 2}}),
                              doctest::Contains("not inside"));
            CHECK_THROWS(draw_mesh(rect{0, 0, 8, 8}, picture, {}, {.source = rect{-1, 0, 2, 2}}));
            CHECK_THROWS(draw_mesh(rect{0, 0, 8, 8}, picture, {}, {.source = rect{0, 0, 0, 2}}));
            CHECK_THROWS(draw_mesh(rect{0, 0, 8, 8}, source, {}, {.source = rect{0, 1, 4, 2}}));
            CHECK_NOTHROW(draw_mesh(rect{0, 0, 8, 8}, source, {}, {.source = rect{0, 0, 4, 2}}));
        }
        SUBCASE("an empty picture draws nothing, in an atlas of pages or of none; a part of it is not inside it") {
            image_bank only_empty;
            only_empty.entries.push_back({image{}, 0});
            const atlas no_pages = atlas::create(build_atlas(only_empty));
            image_bank mixed;
            mixed.entries.push_back({picture_image({2, 2}), 0});
            mixed.entries.push_back({image{}, 1});
            const atlas paged = atlas::create(build_atlas(mixed), atlas_texture_format::rgba, texture_filter::nearest);
            const target fresh;
            int calls = 0;
            const mesh_effect count = [&](mesh_grid&) { ++calls; };
            for (const atlas_address& a : {no_pages.address(0), paged.address(1)}) {
                CHECK_NOTHROW(draw_mesh(rect{0, 0, 8, 8}, a, {}));
                CHECK_NOTHROW(draw_mesh(rect{0, 0, 8, 8}, a, {count}));
                CHECK_THROWS_WITH(draw_mesh(rect{0, 0, 8, 8}, a, {}, {.source = rect{0, 0, 1, 1}}),
                                  doctest::Contains("not inside"));
            }
            CHECK(calls == 0);
            CHECK(blank(fresh.frame()));
        }
        SUBCASE("an atlas that is not registered, or an index out of range") {
            const image_atlas unregistered = build_atlas(picture_image({2, 2}));
            CHECK_THROWS(draw_mesh(rect{0, 0, 8, 8}, unregistered.address(0), {}));
            CHECK_THROWS(draw_mesh(rect{0, 0, 8, 8}, atlas_address{picture.atlas, 7}, {}));
        }
        SUBCASE("an unknown uv_wrap") {
            CHECK_THROWS_WITH(draw_mesh(rect{0, 0, 8, 8}, source, {}, {.wrap = static_cast <uv_wrap>(7)}),
                              doctest::Contains("uv_wrap"));
        }
        SUBCASE("a texture cannot be drawn into itself") {
            // Before any effect runs.
            int calls = 0;
            CHECK_THROWS_WITH(draw_mesh(rect{0, 0, 8, 8}, t.self(), {[&](mesh_grid&) { ++calls; }}),
                              doctest::Contains("draw_mesh cannot draw a texture into itself"));
            CHECK(calls == 0);
        }
        SUBCASE("with no scene current") {
            app.leave_scene();
            CHECK_THROWS_WITH(draw_mesh(rect{0, 0, 8, 8}, source, {}), doctest::Contains("no scene current"));
            CHECK_THROWS_WITH(draw_mesh(rect{0, 0, 8, 8}, picture, {}), doctest::Contains("no scene current"));
        }
        SUBCASE("a rectangle that is not finite, before any effect runs, with no effects or no picture too") {
            int calls = 0;
            const mesh_effect count = [&](mesh_grid&) { ++calls; };
            constexpr float inf = std::numeric_limits <float>::infinity();
            CHECK_THROWS_WITH(draw_mesh(render_rect{nan, 0.0f, 8.0f, 8.0f}, source, {count}),
                              doctest::Contains("draw_mesh: the rectangle is not finite"));
            CHECK_THROWS(draw_mesh(render_rect{0.0f, inf, 8.0f, 8.0f}, picture, {count}));
            CHECK_THROWS(draw_mesh(render_rect{0.0f, 0.0f, inf, 8.0f}, source, {}));
            CHECK_THROWS(draw_mesh(render_rect{0.0f, 0.0f, 8.0f, nan}, picture, {}));
            CHECK_THROWS(draw_mesh(render_rect{0.0f, 0.0f, nan, 8.0f}, none, {}));
            // Finite, but its right edge is not.
            CHECK_THROWS_WITH(draw_mesh(render_rect{3e38f, 0.0f, 3e38f, 8.0f}, source, {count}),
                              doctest::Contains("far edges"));
            CHECK_THROWS(draw_mesh(render_rect{0.0f, 3e38f, 8.0f, 3e38f}, picture, {}));
            CHECK(calls == 0);
        }
        SUBCASE("an invalid address, or a rectangle with no area, draws nothing and calls no effect") {
            int calls = 0;
            const mesh_effect count = [&](mesh_grid&) { ++calls; };
            const image frame = drawn([&] {
                draw_mesh(rect{0, 0, 8, 8}, none, {count});
                draw_mesh(rect{0, 0, 0, 8}, picture, {count});
                draw_mesh(render_rect{0.0f, 0.0f, 8.0f, -1.0f}, source, {count});
            });
            CHECK(calls == 0);
            CHECK(blank(frame));
        }
    }
}
