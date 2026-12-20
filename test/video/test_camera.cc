//
// Created by igor on 19/12/2026.
//
// The camera (painter.md §2.20, RM2 step 5): a draw at a world_pos goes through the scene's
// camera onto the layer drawn; one at a point or a render_pos does not. A world_pos draw is a
// render_pos draw at the projected point, its scale multiplied by the zoom.

#include <doctest/doctest.h>

#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/image/image_bank.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/painter/camera.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/sprite/draw_sprite.hh>
#include <neutrino/video/sprite/sprite.hh>
#include <neutrino/video/sprite/sprite_instance.hh>
#include <neutrino/video/texture/texture.hh>

#include "scene/scenes_manager.hh"
#include "services/service_locator.hh"
#include "video/texture/target_geometry.hh"   // internal: a logical presentation on a texture
#include "test_application.hh"

#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <utility>

using namespace neutrino;

namespace {
    constexpr float infinite = std::numeric_limits <float>::infinity();
    constexpr float not_a_number = std::numeric_limits <float>::quiet_NaN();

    // A picture of @p side pixels square, each pixel a colour of its own, so a flip, a shift or a
    // scale shows.
    image patterned(int side) {
        auto b = rgba_image_builder(dim{side, side});
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) {
                b.set(x, y, color{static_cast <std::uint8_t>(40 + 30 * x), static_cast <std::uint8_t>(40 + 30 * y),
                                  160, 255});
            }
        }
        return std::move(b).build();
    }

    // A one-picture atlas: patterned(@p side), held by @p pivot, nearest-filtered so scaled pixels
    // keep their colour.
    atlas make_picture(int side = 3, anchor pivot = anchor::top_left) {
        image_bank bank;
        bank.entries.push_back({patterned(side), 0u, pivot});
        return atlas::create(build_atlas(bank), atlas_texture_format::rgba, texture_filter::nearest);
    }

    // A target of @p size to draw into, cleared to black and bound; frame() reads it back.
    class target {
        public:
            explicit target(dim size = {32, 32})
                : m_texture(make(size)), m_scope(m_texture.bind(colors::black)) {
            }

            [[nodiscard]] image frame() const {
                return get_renderer().read_pixels().value();
            }

        private:
            [[nodiscard]] static texture make(dim size) {
                auto t = texture::create(size, texture_access::target);
                REQUIRE(t.has_value());
                return std::move(*t);
            }

            texture m_texture;
            renderer_target_scope m_scope; // after m_texture: unbinds before it is destroyed
    };

    // What @p draw draws into a black target of @p size, read back once it is no longer bound.
    image drawn(const std::function <void()>& draw, dim size = {32, 32}) {
        auto t = texture::create(size, texture_access::target);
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

    bool same_frames(const image& a, const image& b) {
        REQUIRE(a.width() == b.width());
        REQUIRE(a.height() == b.height());
        for (int y = 0; y < static_cast <int>(a.height()); ++y) {
            for (int x = 0; x < static_cast <int>(a.width()); ++x) {
                const color p = at(a, x, y);
                const color q = at(b, x, y);
                if (p.r != q.r || p.g != q.g || p.b != q.b || p.a != q.a) {
                    return false;
                }
            }
        }
        return true;
    }

    int lit_count(const image& frame) {
        int n = 0;
        for (int y = 0; y < static_cast <int>(frame.height()); ++y) {
            for (int x = 0; x < static_cast <int>(frame.width()); ++x) {
                const color c = at(frame, x, y);
                n += (c.r | c.g | c.b) != 0 ? 1 : 0;
            }
        }
        return n;
    }

    // The application's scenes_manager with an empty stack, so a test builds its own.
    scenes_manager& empty_manager() {
        scenes_manager& mgr = service_locator::instance().get_scenes_manager();
        mgr.finish();
        REQUIRE(mgr.empty());
        return mgr;
    }

    // A scene whose on_enter and render() run what the test gives it.
    class probe_scene final : public base_scene {
        public:
            std::function <void()> enter = [] {};
            std::function <void()> draw = [] {};

            void on_enter() override { enter(); }
            void fixed_update(sim_duration, const input_snapshot&) override {}
            void render() override { draw(); }
            [[nodiscard]] scene_flags flags() const override { return scene_flags::passes_input; }
    };
}

TEST_SUITE("neutrino::camera") {
    TEST_CASE("a draw at a world_pos with no camera set fails, saying so") {
        test::test_application app("camera none");
        const atlas pic = make_picture();
        const sprite still = sprite::create(pic.address(0));
        const sprite_instance playing{still};
        const target t;

        CHECK_THROWS_WITH(draw_picture(world_pos{1.0f, 1.0f}, pic.address(0)), doctest::Contains("set_camera"));
        CHECK_THROWS_WITH(draw_sprite(world_pos{1.0f, 1.0f}, still, 0), doctest::Contains("set_camera"));
        CHECK_THROWS_WITH(draw_sprite(world_pos{1.0f, 1.0f}, playing), doctest::Contains("set_camera"));
        // The draw's own arguments are checked first, as given.
        CHECK_THROWS_WITH(draw_picture(world_pos{1.0f, 1.0f}, pic.address(0), {.scale = 0.0f}),
                          doctest::Contains("picture scale"));
        // Screen positions need none.
        CHECK_NOTHROW(draw_picture(point{1, 1}, pic.address(0)));
        CHECK_NOTHROW(draw_picture(render_pos{1.0f, 1.0f}, pic.address(0)));

        set_camera(camera{});
        CHECK_NOTHROW(draw_picture(world_pos{1.0f, 1.0f}, pic.address(0)));
        // A state pushed without one has none.
        push_state(painter_state{});
        CHECK_THROWS(draw_picture(world_pos{1.0f, 1.0f}, pic.address(0)));
        pop_state();
        CHECK_NOTHROW(draw_picture(world_pos{1.0f, 1.0f}, pic.address(0)));
    }

    TEST_CASE("a world_pos draw equals a render_pos draw at the projected point, unrounded") {
        test::test_application app("camera projection");
        const atlas pic = make_picture(3, anchor::centre);
        const sprite still = sprite::create(pic.address(0));
        const sprite_instance playing{still};
        // (p - target) * zoom + size / 2 on a 32 x 32 target: (94.25 - 100) + 16, (45.5 - 50) + 16.
        set_camera(camera{.target = {100.0f, 50.0f}});
        const world_pos p{94.25f, 45.5f};
        const render_pos projected{10.25f, 11.5f};
        const quad_params params{.flip = flip_mode::horizontal, .rotation_degrees = 90.0f};

        const image expected = drawn([&] { draw_picture(projected, pic.address(0), params); });
        CHECK(lit_count(expected) == 9);
        CHECK(same_frames(drawn([&] { draw_picture(p, pic.address(0), params); }), expected));
        CHECK(same_frames(drawn([&] { draw_sprite(p, still, 0, params); }), expected));
        CHECK(same_frames(drawn([&] { draw_sprite(p, playing, params); }), expected));
    }

    TEST_CASE("the zoom scales the distance from the target and the picture, times its own scale") {
        test::test_application app("camera zoom");
        const atlas pic = make_picture(3);
        // (97 - 100) * 2 + 16 = 10, (47 - 50) * 2 + 16 = 10.
        set_camera(camera{.target = {100.0f, 50.0f}, .zoom = 2.0f});

        const image twice = drawn([&] { draw_picture(render_pos{10.0f, 10.0f}, pic.address(0), {.scale = 2.0f}); });
        CHECK(lit_count(twice) == 36);
        CHECK(same_frames(drawn([&] { draw_picture(world_pos{97.0f, 47.0f}, pic.address(0)); }), twice));

        const image thrice = drawn([&] { draw_picture(render_pos{10.0f, 10.0f}, pic.address(0), {.scale = 3.0f}); });
        CHECK(lit_count(thrice) == 81);
        CHECK(same_frames(drawn([&] { draw_picture(world_pos{97.0f, 47.0f}, pic.address(0), {.scale = 1.5f}); }),
                          thrice));
        // A scale that is fine on its own, but not times the zoom, is refused, naming the zoom.
        set_camera(camera{.zoom = 1e20f});
        CHECK_THROWS_WITH(draw_picture(world_pos{}, pic.address(0), {.scale = 1e19f}), doctest::Contains("zoom"));
        set_camera(camera{.zoom = 1e-20f});
        CHECK_THROWS_WITH(draw_picture(world_pos{}, pic.address(0), {.scale = 1e-26f}), doctest::Contains("zoom"));
    }

    TEST_CASE("with_parallax moves the target toward the rest, per axis, keeping the zoom and the rest") {
        const camera c{.target = {100.0f, 40.0f}, .zoom = 2.0f, .parallax_rest = {20.0f, 0.0f}};
        const camera plane = c.with_parallax(0.25f, 0.5f);
        CHECK(plane.target == world_pos{40.0f, 20.0f});        // 20 + 0.25 * 80, 0 + 0.5 * 40
        CHECK(plane.zoom == 2.0f);
        CHECK(plane.parallax_rest == c.parallax_rest);
        CHECK(c.with_parallax(1.0f, 1.0f) == c);                // moves with the world
        CHECK(c.with_parallax(0.0f, 0.0f).target == c.parallax_rest);   // stays at the rest
        CHECK(c.with_parallax(2.0f, 1.0f).target == world_pos{180.0f, 40.0f});   // a foreground plane

        // Where the target is the rest, every plane lines up.
        const camera rested{.target = {7.0f, 9.0f}, .parallax_rest = {7.0f, 9.0f}};
        CHECK(rested.with_parallax(0.3f, 0.6f) == rested);

        CHECK_THROWS((void) c.with_parallax(not_a_number, 1.0f));
        CHECK_THROWS((void) c.with_parallax(1.0f, infinite));
    }

    TEST_CASE("a plane drawn through with_parallax moves at its factor as the target moves") {
        test::test_application app("camera parallax");
        const atlas pic = make_picture(3);
        camera c{.target = {0.0f, 0.0f}};
        const auto plane_at = [&] {
            set_camera(c.with_parallax(0.5f, 0.5f));
            return drawn([&] { draw_picture(world_pos{0.0f, 0.0f}, pic.address(0)); });
        };
        CHECK(same_frames(plane_at(), drawn([&] { draw_picture(render_pos{16.0f, 16.0f}, pic.address(0)); })));
        c.target = {8.0f, -4.0f};                               // the plane moves 4 left, 2 down
        CHECK(same_frames(plane_at(), drawn([&] { draw_picture(render_pos{12.0f, 18.0f}, pic.address(0)); })));
    }

    TEST_CASE("the camera's screen is the target drawn, its render size read at the draw") {
        test::test_application app("camera screen");
        const atlas pic = make_picture(2);
        set_camera(camera{});                                   // the world origin at the centre

        SUBCASE("each target's own centre") {
            for (const dim size : {dim{32, 32}, dim{64, 32}, dim{20, 40}}) {
                const render_pos centre{static_cast <float>(size.width) / 2.0f, static_cast <float>(size.height) / 2.0f};
                CHECK(same_frames(drawn([&] { draw_picture(world_pos{}, pic.address(0)); }, size),
                                  drawn([&] { draw_picture(centre, pic.address(0)); }, size)));
            }
        }
        SUBCASE("under a logical presentation, the centre of its render space") {
            // 64 x 64 pixels presenting 32 x 32 render units: the centre is render (16, 16).
            detail::target_geometry presented{dim{64, 64}};
            presented.logical = dim{32, 32};
            presented.mode = sdlpp::logical_presentation::letterbox; // sdlpp-ok: internal
            const auto with_presentation = [&](const std::function <void()>& draw) {
                return drawn([&] {
                    detail::apply_presentation(presented);
                    draw();
                }, dim{64, 64});
            };
            const image expected = with_presentation([&] { draw_picture(render_pos{16.0f, 16.0f}, pic.address(0)); });
            CHECK(lit_count(expected) == 16);                     // 2 x 2 render units, 2 pixels each
            CHECK(same_frames(with_presentation([&] { draw_picture(world_pos{}, pic.address(0)); }), expected));
        }
    }

    TEST_CASE("pop_state restores the camera, and each scene keeps its own") {
        test::test_application app("camera state");
        const camera a{.target = {1.0f, 2.0f}};
        const camera b{.target = {3.0f, 4.0f}, .zoom = 2.0f};
        set_camera(a);

        push_state();
        set_camera(b);
        CHECK(get_painter_state().camera == b);
        pop_state();
        CHECK(get_painter_state().camera == a);
        WITH_STATE() {
            set_camera(b);
        }
        CHECK(get_painter_state().camera == a);

        // A scene starts with none, and keeps what it sets across its calls.
        scenes_manager& mgr = empty_manager();
        auto out = texture::create(dim{4, 4}, texture_access::target);
        REQUIRE(out.has_value());
        auto binding = out->bind();
        auto owned = std::make_unique <probe_scene>();
        probe_scene* scene = owned.get();
        std::optional <camera> at_enter{a};
        std::optional <camera> at_render;
        scene->enter = [&] {
            at_enter = get_painter_state().camera;
            set_camera(b);
        };
        scene->draw = [&] { at_render = get_painter_state().camera; };
        mgr.push_scene_sync(std::move(owned));
        mgr.render();
        CHECK_FALSE(at_enter.has_value());
        CHECK(at_render == b);
        CHECK(get_painter_state().camera == a);                 // the test's own scene's
        mgr.finish();
    }

    TEST_CASE("visible_world_bounds is the world area the target shows") {
        test::test_application app("camera bounds");
        const camera c{.target = {100.0f, 50.0f}, .zoom = 2.0f};
        const atlas pic = make_picture(1);

        const target square;                                    // 32 x 32: 8 world pixels each way
        CHECK(visible_world_bounds(c) == world_bounds{{92.0f, 42.0f}, {108.0f, 58.0f}});
        CHECK(visible_world_bounds(camera{.target = {100.0f, 50.0f}, .zoom = 0.5f})
              == world_bounds{{68.0f, 18.0f}, {132.0f, 82.0f}});
        // Its corner is the target's corner.
        set_camera(c);
        draw_picture(world_pos{92.0f, 42.0f}, pic.address(0));
        const image frame = square.frame();
        CHECK(lit_count(frame) == 4);                           // one world pixel, 2 x 2
        CHECK((at(frame, 0, 0).r | at(frame, 1, 1).r) != 0);
        {
            const target wide(dim{64, 32});
            CHECK(visible_world_bounds(c) == world_bounds{{84.0f, 42.0f}, {116.0f, 58.0f}});
        }

        CHECK_THROWS((void) visible_world_bounds(camera{.zoom = 0.0f}));
        CHECK_THROWS((void) visible_world_bounds(camera{.zoom = -2.0f}));
        CHECK_THROWS((void) visible_world_bounds(camera{.target = {not_a_number, 0.0f}}));
        CHECK_THROWS((void) visible_world_bounds(camera{.parallax_rest = {0.0f, infinite}}));
        // A zoom so close to 0 that the area is not finite: drawn through, but no bounds.
        const camera tiny{.zoom = 1e-40f};
        CHECK_NOTHROW(set_camera(tiny));
        CHECK_THROWS_WITH((void) visible_world_bounds(tiny), doctest::Contains("too large"));
    }

    TEST_CASE("to_render_coords and to_world_coords project through a camera, on the bound target's size") {
        test::test_application app("camera coordinates");
        const camera c{.target = {100.0f, 50.0f}, .zoom = 2.0f};
        {
            const target square;                                // 32 x 32: 8 world pixels each way
            CHECK(to_render_coords(world_pos{100.0f, 50.0f}, c) == render_pos{16.0f, 16.0f});
            CHECK(to_render_coords(world_pos{92.0f, 42.0f}, c) == render_pos{0.0f, 0.0f});
            CHECK(to_render_coords(world_pos{103.5f, 44.25f}, c) == render_pos{23.0f, 4.5f});
            CHECK(to_world_coords(render_pos{0.0f, 0.0f}, c) == world_pos{92.0f, 42.0f});
            CHECK(to_world_coords(render_pos{23.0f, 4.5f}, c) == world_pos{103.5f, 44.25f});
            // where a draw at the world point lands
            const atlas pic = make_picture(1);
            set_camera(camera{.target = c.target});
            const world_pos p{94.0f, 45.0f};
            const render_pos projected = to_render_coords(p, camera{.target = c.target});
            CHECK(same_frames(drawn([&] { draw_picture(p, pic.address(0)); }),
                              drawn([&] { draw_picture(projected, pic.address(0)); })));
        }
        {
            const target wide(dim{64, 32});
            CHECK(to_render_coords(world_pos{100.0f, 50.0f}, c) == render_pos{32.0f, 16.0f});
            CHECK(to_world_coords(render_pos{0.0f, 0.0f}, c) == world_pos{84.0f, 42.0f});
        }
        // No target bound: the render size
        const dim size = render_size();
        CHECK(to_render_coords(c.target, c) == render_pos{size.width / 2.0f, size.height / 2.0f});
        CHECK(to_world_coords(render_pos{size.width / 2.0f, size.height / 2.0f}, c) == c.target);

        CHECK_THROWS((void) to_render_coords(world_pos{}, camera{.zoom = 0.0f}));
        // A zoom below zero gives finite, wrong results: the camera check refuses it
        CHECK_THROWS_WITH((void) to_render_coords(world_pos{}, camera{.zoom = -1.0f}),
                          doctest::Contains("the zoom must be finite and positive"));
        CHECK_THROWS_WITH((void) to_world_coords(render_pos{}, camera{.zoom = -1.0f}),
                          doctest::Contains("the zoom must be finite and positive"));
        CHECK_THROWS((void) to_world_coords(render_pos{}, camera{.target = {not_a_number, 0.0f}}));
        CHECK_THROWS_WITH((void) to_render_coords(world_pos{3e38f, 0.0f}, camera{.zoom = 10.0f}),
                          doctest::Contains("not finite"));
        CHECK_THROWS_WITH((void) to_world_coords(render_pos{3e38f, 0.0f}, camera{.zoom = 1e-3f}),
                          doctest::Contains("not finite"));
    }

    TEST_CASE("a camera whose zoom is not finite and positive, or whose positions are not finite, is refused") {
        test::test_application app("camera refused");
        const camera good{.target = {1.0f, 1.0f}};
        set_camera(good);
        const camera refused[] = {
            camera{.zoom = 0.0f}, camera{.zoom = -1.0f}, camera{.zoom = infinite}, camera{.zoom = not_a_number},
            camera{.target = {not_a_number, 0.0f}}, camera{.target = {0.0f, infinite}},
            camera{.parallax_rest = {infinite, 0.0f}}, camera{.parallax_rest = {0.0f, not_a_number}},
        };
        for (const camera& bad : refused) {
            CHECK_THROWS(set_camera(bad));
            painter_state s;
            s.camera = bad;
            CHECK_THROWS(push_state(s));
            CHECK_THROWS([&] { auto scope = scoped_state(s); }());
        }
        CHECK(get_painter_state().camera == good);              // nothing set
        CHECK_THROWS(pop_state());                              // nothing pushed
    }
}
