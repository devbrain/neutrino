//
// draw_geometry (painter.md §2.17, R58): triangles with a colour at each corner, untextured, showing
// an atlas picture (uv 0..1 over the picture) or a texture (uv 0..1 over it, clamped or repeated).
// Pixels are read back from an offscreen target.
//
// The software renderer the tests run on turns an axis-aligned textured quad back into a plain
// copy while the address mode is clamp (SDL_SW_RenderGeometryRaw in SDL_render.c); uv beyond the
// texture's edge is therefore checked on a triangle, which it rasterises. It also fills a
// one-colour untextured axis-aligned quad with blend `blend`, whatever the renderer's blend mode,
// and leaves a textured one's vertex colour on the texture as its tint: a blend other than
// `blend` is checked on a triangle, and a colour other than white is never left for a later draw.
//
#include <doctest/doctest.h>

#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/image/image_bank.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/painter/draw_geometry.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"
#include "video/painter/draw_common.hh"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <span>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    constexpr int target_size = 32;
    constexpr std::array <int, 6> quad_indices{0, 1, 2, 0, 2, 3};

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

    // A texture whose texels are pixel_of(x, y); fixed, straight, nearest-filtered.
    texture picture_texture(dim size) {
        auto t = texture::from_image(picture_image(size));
        REQUIRE(t.has_value());
        return std::move(*t);
    }

    // The corners of @p r, clockwise from the top-left, each @p c, with uv spanning @p uv0 .. @p uv1.
    std::array <vertex, 4> quad(const render_rect& r, color c = colors::white, uv_pos uv0 = {0.0f, 0.0f},
                                uv_pos uv1 = {1.0f, 1.0f}) {
        return {vertex{{r.x, r.y}, c, {uv0.u, uv0.v}}, vertex{{r.x + r.w, r.y}, c, {uv1.u, uv0.v}},
                vertex{{r.x + r.w, r.y + r.h}, c, {uv1.u, uv1.v}}, vertex{{r.x, r.y + r.h}, c, {uv0.u, uv1.v}}};
    }

    // The same rectangle as two triangles of three vertices each, for the form with no indices.
    std::vector <vertex> quad_list(const render_rect& r, color c) {
        const auto q = quad(r, c);
        return {q[0], q[1], q[2], q[0], q[2], q[3]};
    }

    // A target to draw into, cleared to black; frame() reads it back.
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
}

TEST_SUITE("neutrino::video::draw_geometry") {
    TEST_CASE("untextured triangles cover what draw_rect_fill covers, with indices or without") {
        test::test_application app("draw_geometry untextured");
        const render_rect r{8.0f, 6.0f, 10.0f, 7.0f};
        const image by_rect = drawn([] { draw_rect_fill(rect{8, 6, 10, 7}, colors::red); });
        const image indexed = drawn([&] { draw_geometry(quad(r, colors::red), quad_indices); });
        const image listed = drawn([&] { draw_geometry(quad_list(r, colors::red)); });

        CHECK(lit_box(indexed, rect{8, 6, 10, 7}));
        CHECK(same_rgb(at(indexed, 8, 6), colors::red));
        CHECK(same_frames(indexed, by_rect));
        CHECK(same_frames(listed, by_rect));
    }

    TEST_CASE("untextured, the corners' colours are interpolated and the draw colour is not read") {
        test::test_application app("draw_geometry gradient");
        set_draw_color(colors::green);
        const render_rect r{0.0f, 0.0f, 32.0f, 4.0f};
        std::array <vertex, 4> q = quad(r, colors::red);
        q[1].color = colors::blue;
        q[2].color = colors::blue;

        const image frame = drawn([&] { draw_geometry(q, quad_indices); });
        const color left = at(frame, 0, 1);
        const color middle = at(frame, 16, 1);
        const color right = at(frame, 31, 1);
        CHECK(left.r > 230);
        CHECK(left.b < 25);
        CHECK(right.b > 230);
        CHECK(right.r < 25);
        CHECK(middle.r > 100);
        CHECK(middle.r < 155);
        CHECK(middle.b > 100);
        CHECK(middle.b < 155);
        CHECK(left.g == 0);
        CHECK(middle.g == 0);
    }

    TEST_CASE("untextured triangles blend with the painter state's blend") {
        test::test_application app("draw_geometry blend");
        const color half_red{255, 0, 0, 128};
        const image blended = drawn([&] { draw_geometry(quad({4.0f, 4.0f, 4.0f, 4.0f}, half_red), quad_indices); });
        CHECK(same_rgb(at(blended, 5, 5), color{128, 0, 0, 255}, 2));

        // A triangle: the software renderer fills a one-colour axis-aligned quad with blend
        // `blend` whatever the renderer's blend mode (SDL_SW_RenderGeometryRaw).
        set_draw_blend_mode(blend_mode::add);
        const std::array <vertex, 3> triangle{vertex{{0.0f, 0.0f}, colors::red}, vertex{{16.0f, 0.0f}, colors::red},
                                              vertex{{0.0f, 16.0f}, colors::red}};
        const image added = drawn([&] {
            draw_rect_fill(rect{4, 4, 4, 4}, color{0, 0, 200, 255});
            draw_geometry(triangle);
        });
        CHECK(same_rgb(at(added, 5, 5), color{255, 0, 200, 255}, 2));
        CHECK(same_rgb(at(added, 1, 1), colors::red));
    }

    TEST_CASE("positions snap to whole pixels under pixel_snap::logical") {
        test::test_application app("draw_geometry snap");
        const snap_scope snap(pixel_snap::logical);
        const image whole = drawn([&] { draw_geometry(quad({8.0f, 8.0f, 6.0f, 6.0f}, colors::red), quad_indices); });
        const image fractional = drawn([&] {
            draw_geometry(quad({8.4f, 7.6f, 5.8f, 6.3f}, colors::red), quad_indices);
        });
        CHECK(same_frames(whole, fractional));
    }

    TEST_CASE("an atlas picture: uv 0..1 spans the picture, wherever it was packed") {
        test::test_application app("draw_geometry picture");
        image_bank bank;
        bank.entries.push_back({picture_image({2, 2}), 0});
        bank.entries.push_back({picture_image({3, 3}), 1});
        bank.entries.push_back({picture_image({5, 2}), 2});
        const atlas uploaded = atlas::create(build_atlas(bank), atlas_texture_format::rgba, texture_filter::nearest);
        const atlas_address third = uploaded.address(2);

        const image by_picture = drawn([&] { draw_picture(point{8, 8}, third); });
        const image by_geometry = drawn([&] { draw_geometry(quad({8.0f, 8.0f, 5.0f, 2.0f}), quad_indices, third); });
        const image listed = drawn([&] { draw_geometry(quad_list({8.0f, 8.0f, 5.0f, 2.0f}, colors::white), third); });
        CHECK(same_frames(by_picture, by_geometry));
        CHECK(same_frames(by_picture, listed));

        SUBCASE("a part of it") {
            const image part = drawn([&] {
                draw_geometry(quad({8.0f, 8.0f, 2.0f, 2.0f}, colors::white, {0.6f, 0.0f}, {1.0f, 1.0f}),
                              quad_indices, third);
            });
            CHECK(lit_box(part, rect{8, 8, 2, 2}));
            for (int y = 0; y < 2; ++y) {
                for (int x = 0; x < 2; ++x) {
                    CHECK(same_rgb(at(part, 8 + x, 8 + y), pixel_of(3 + x, y)));
                }
            }
        }
        SUBCASE("the vertex colour multiplies it") {
            const image tinted = drawn([&] {
                draw_geometry(quad({8.0f, 8.0f, 5.0f, 2.0f}, color{128, 255, 255, 255}), quad_indices, third);
            });
            const color c = pixel_of(1, 1);
            CHECK(same_rgb(at(tinted, 9, 9), color{static_cast <std::uint8_t>(c.r * 128 / 255), c.g, c.b, 255}, 1));
        }
    }

    TEST_CASE("a texture: uv beyond its edge is clamped or repeated") {
        test::test_application app("draw_geometry texture wrap");
        const texture source = picture_texture({2, 2});
        // One triangle over the top-left of the target, uv 0..2 along each edge: a pixel column
        // px shows texel floor((px + 0.5) / 4), repeated or held at the last one.
        const std::array <vertex, 3> triangle{vertex{{0.0f, 0.0f}, colors::white, {0.0f, 0.0f}},
                                              vertex{{16.0f, 0.0f}, colors::white, {2.0f, 0.0f}},
                                              vertex{{0.0f, 16.0f}, colors::white, {0.0f, 2.0f}}};

        const image clamped = drawn([&] { draw_geometry(triangle, source); });
        CHECK(same_rgb(at(clamped, 1, 1), pixel_of(0, 0)));
        CHECK(same_rgb(at(clamped, 6, 1), pixel_of(1, 0)));
        CHECK(same_rgb(at(clamped, 10, 1), pixel_of(1, 0)));
        CHECK(same_rgb(at(clamped, 1, 10), pixel_of(0, 1)));

        const image repeated = drawn([&] { draw_geometry(triangle, source, uv_wrap::repeat); });
        CHECK(same_rgb(at(repeated, 1, 1), pixel_of(0, 0)));
        CHECK(same_rgb(at(repeated, 6, 1), pixel_of(1, 0)));
        CHECK(same_rgb(at(repeated, 10, 1), pixel_of(0, 0)));
        CHECK(same_rgb(at(repeated, 1, 10), pixel_of(0, 0)));

        SUBCASE("each textured draw puts back the renderer's address mode it found") {
            const atlas uploaded = atlas::create(build_atlas(picture_image({2, 2})), atlas_texture_format::rgba,
                                                 texture_filter::nearest);
            const atlas_address picture = uploaded.address(0);
            const target t;
            auto& renderer = get_renderer();
            const auto mode = [&] {
                const auto m = renderer.get_texture_address_mode();
                REQUIRE(m.has_value());
                return *m;
            };
            // SDL's default, automatic, then a mode set by someone else.
            const auto found = mode();
            CHECK(found == std::pair{sdlpp::texture_address_mode::automatic, sdlpp::texture_address_mode::automatic});
            draw_geometry(triangle, source);
            draw_geometry(triangle, source, uv_wrap::repeat);
            draw_geometry(quad({4.0f, 4.0f, 2.0f, 2.0f}), quad_indices, picture);
            CHECK(mode() == found);

            constexpr auto wrapped = std::pair{sdlpp::texture_address_mode::wrap, sdlpp::texture_address_mode::wrap};
            REQUIRE(renderer.set_texture_address_mode(sdlpp::texture_address_mode::wrap));
            draw_geometry(triangle, source);
            CHECK(mode() == wrapped);
            draw_geometry(quad({4.0f, 4.0f, 2.0f, 2.0f}), quad_indices, picture);
            CHECK(mode() == wrapped);
            REQUIRE(renderer.set_texture_address_mode(found.first, found.second));
        }
        SUBCASE("a renderer that wraps any size counts no failure for a texture of three by two") {
            const texture odd = picture_texture({3, 2});
            const auto failures = draw_failure_count();
            const image frame = drawn([&] { draw_geometry(triangle, odd, uv_wrap::repeat); });
            CHECK(draw_failure_count() == failures);
            CHECK(same_rgb(at(frame, 1, 1), pixel_of(0, 0)));
        }
    }

    TEST_CASE("a repeat is drawn clamped where a uv leaves 0..1 along a side the renderer cannot wrap") {
        using detail::drawing::repeat_drawn_clamped;
        const auto with_uv = [](uv_pos a, uv_pos b) {
            return std::array <vertex, 3>{vertex{{0.0f, 0.0f}, colors::white, {0.0f, 0.0f}},
                                          vertex{{4.0f, 0.0f}, colors::white, a},
                                          vertex{{0.0f, 4.0f}, colors::white, b}};
        };
        const auto inside = with_uv({1.0f, 0.0f}, {0.0f, 1.0f});
        const auto beyond_u = with_uv({2.0f, 0.0f}, {0.0f, 1.0f});
        const auto beyond_v = with_uv({1.0f, 0.0f}, {0.0f, -0.5f});

        // Within 0..1 a clamp draws the same: nothing to count.
        CHECK_FALSE(repeat_drawn_clamped(inside, {3, 6}, false));
        // Beyond it, only along a side that is not a power of two.
        CHECK(repeat_drawn_clamped(beyond_u, {3, 4}, false));
        CHECK_FALSE(repeat_drawn_clamped(beyond_u, {4, 6}, false));
        CHECK(repeat_drawn_clamped(beyond_v, {4, 6}, false));
        CHECK_FALSE(repeat_drawn_clamped(beyond_v, {3, 4}, false));
        CHECK_FALSE(repeat_drawn_clamped(beyond_u, {4, 8}, false));
        CHECK_FALSE(repeat_drawn_clamped(beyond_u, {1, 1}, false));
        // A renderer that wraps any size clamps nothing.
        CHECK_FALSE(repeat_drawn_clamped(beyond_u, {3, 6}, true));
        CHECK_FALSE(repeat_drawn_clamped(std::span <const vertex>{}, {3, 6}, false));
    }

    TEST_CASE("on a premultiplied texture the vertex colour scales its colour as well as its alpha") {
        test::test_application app("draw_geometry premultiplied");
        auto source = texture::create(dim{4, 4}, texture_access::target); // a target is premultiplied
        REQUIRE(source.has_value());
        REQUIRE(source->alpha_mode() == alpha_mode::premultiplied);
        source->fill(colors::white);

        // Over black, half of opaque white is grey 128; without scaling the colour it was white.
        const image frame = drawn([&] {
            draw_geometry(quad({4.0f, 4.0f, 4.0f, 4.0f}, color{255, 255, 255, 128}), quad_indices, *source);
        });
        CHECK(same_rgb(at(frame, 5, 5), color{128, 128, 128, 255}, 2));
    }

    TEST_CASE("what draw_geometry refuses, and what it skips") {
        test::test_application app("draw_geometry errors");
        const atlas uploaded = atlas::create(build_atlas(picture_image({2, 2})), atlas_texture_format::rgba,
                                             texture_filter::nearest);
        const atlas_address picture = uploaded.address(0);
        const atlas_address none{atlas_id{}, 0};
        const texture source = picture_texture({2, 2});
        const auto q = quad({4.0f, 4.0f, 4.0f, 4.0f});
        constexpr float nan = std::numeric_limits <float>::quiet_NaN();

        SUBCASE("triangles that are not whole fail, whatever they show") {
            const std::array <vertex, 4> four = q;
            const std::array <int, 4> four_indices{0, 1, 2, 0};
            const std::array <int, 3> beyond{0, 1, 4};
            const std::array <int, 3> negative{0, -1, 2};
            CHECK_THROWS_WITH(draw_geometry(four), doctest::Contains("multiple of three"));
            CHECK_THROWS_WITH(draw_geometry(q, four_indices), doctest::Contains("multiple of three"));
            CHECK_THROWS_WITH(draw_geometry(q, beyond), doctest::Contains("out of range"));
            CHECK_THROWS(draw_geometry(q, negative));
            CHECK_THROWS(draw_geometry(four, picture));
            CHECK_THROWS(draw_geometry(q, beyond, none));
            CHECK_THROWS(draw_geometry(four, source));
            CHECK_THROWS(draw_geometry(std::span <const vertex>{}, beyond));
        }
        SUBCASE("positions and uv must be finite") {
            auto bad_position = q;
            bad_position[2].position.x = nan;
            auto bad_uv = q;
            bad_uv[1].uv.v = std::numeric_limits <float>::infinity();
            CHECK_THROWS_WITH(draw_geometry(bad_position, quad_indices), doctest::Contains("not finite"));
            CHECK_THROWS_WITH(draw_geometry(bad_uv, quad_indices, source), doctest::Contains("not finite"));
        }
        SUBCASE("a picture's uv must be within 0..1, also for an invalid address") {
            const auto beyond_picture = quad({4.0f, 4.0f, 4.0f, 4.0f}, colors::white, {0.0f, 0.0f}, {1.5f, 1.0f});
            CHECK_THROWS_WITH(draw_geometry(beyond_picture, quad_indices, picture), doctest::Contains("0..1"));
            CHECK_THROWS(draw_geometry(beyond_picture, quad_indices, none));
            CHECK_NOTHROW(draw_geometry(beyond_picture, quad_indices, source, uv_wrap::repeat));
        }
        SUBCASE("an atlas that is not registered, or an index out of range, fails") {
            const image_atlas unregistered = build_atlas(picture_image({2, 2}));
            CHECK_THROWS(draw_geometry(q, quad_indices, unregistered.address(0)));
            CHECK_THROWS(draw_geometry(q, quad_indices, atlas_address{picture.atlas, 1}));
        }
        SUBCASE("an unknown uv_wrap fails") {
            CHECK_THROWS_WITH(draw_geometry(q, quad_indices, source, static_cast <uv_wrap>(7)),
                              doctest::Contains("uv_wrap"));
        }
        SUBCASE("a texture cannot be drawn into itself") {
            const target t;
            CHECK_THROWS_WITH(draw_geometry(q, quad_indices, t.self()), doctest::Contains("into itself"));
        }
        SUBCASE("an invalid address, or no vertices, draws nothing") {
            const image frame = drawn([&] {
                CHECK_NOTHROW(draw_geometry(q, quad_indices, none));
                CHECK_NOTHROW(draw_geometry(std::span <const vertex>{}));
                CHECK_NOTHROW(draw_geometry(std::span <const vertex>{}, picture));
                CHECK_NOTHROW(draw_geometry(std::span <const vertex>{}, source));
            });
            CHECK(lit_box(frame, rect{0, 0, 0, 0}));
        }
        SUBCASE("an empty picture draws nothing, in an atlas of pages or of none") {
            image_bank only_empty;
            only_empty.entries.push_back({image{}, 0});
            const atlas no_pages = atlas::create(build_atlas(only_empty));
            image_bank mixed;
            mixed.entries.push_back({picture_image({2, 2}), 0});
            mixed.entries.push_back({image{}, 1});
            const atlas paged = atlas::create(build_atlas(mixed), atlas_texture_format::rgba, texture_filter::nearest);
            const image frame = drawn([&] {
                CHECK_NOTHROW(draw_geometry(q, quad_indices, no_pages.address(0)));
                CHECK_NOTHROW(draw_geometry(q, quad_indices, paged.address(1)));
            });
            CHECK(lit_box(frame, rect{0, 0, 0, 0}));
        }
        SUBCASE("indices given and none of them draw nothing, whatever the vertices") {
            // Four vertices: taken in threes they would fail, six would draw two triangles.
            const std::array <vertex, 4> four = q;
            const auto six = quad_list({4.0f, 4.0f, 4.0f, 4.0f}, colors::red);
            const std::span <const int> no_indices{};
            const image frame = drawn([&] {
                CHECK_NOTHROW(draw_geometry(four, no_indices));
                CHECK_NOTHROW(draw_geometry(six, no_indices));
                CHECK_NOTHROW(draw_geometry(four, no_indices, picture));
                CHECK_NOTHROW(draw_geometry(four, no_indices, source));
            });
            CHECK(lit_box(frame, rect{0, 0, 0, 0}));
        }
        SUBCASE("with no scene current it fails") {
            app.leave_scene();
            CHECK_THROWS_WITH(draw_geometry(q, quad_indices), doctest::Contains("no scene current"));
            CHECK_THROWS_WITH(draw_geometry(q, quad_indices, none), doctest::Contains("no scene current"));
            CHECK_THROWS_WITH(draw_geometry(q, quad_indices, source), doctest::Contains("no scene current"));
        }
    }
}

