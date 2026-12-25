#include <doctest/doctest.h>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include "video/atlas/atlas_registration.hh"
#include "video/world/draw_sheet_sprite.hh"
#include "video/painter/triangle_raster.hh"
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/world/sprite_sheet.hh>

#include "test_application.hh"

#include <functional>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

// Draws return void; a draw "succeeded" when SDL rejected nothing, i.e. the engine's
// draw-failure counter did not move across the call.
#define CHECK_DRAWS(...)                                                           \
    do {                                                                           \
        const auto draw_failures_before_ = neutrino::draw_failure_count();         \
        __VA_ARGS__;                                                               \
        CHECK(neutrino::draw_failure_count() == draw_failures_before_);            \
    } while (false)

namespace {
    // Brace-init pins: a braced {x, y} must keep selecting the integer overloads -- the
    // render_pos / render_rect forms are constrained templates precisely so this stays
    // unambiguous. Never called; it only has to compile.
    [[maybe_unused]] void brace_init_still_selects_integer_overloads(neutrino::atlas_address picture) {
        neutrino::draw_point({1, 2});
        neutrino::draw_point({1, 2}, sdlpp::colors::red);
        neutrino::draw_line({0, 0}, {5, 5});
        neutrino::draw_rect({0, 0, 4, 4});
        neutrino::draw_rect_fill({0, 0, 4, 4}, sdlpp::colors::red);
        neutrino::draw_picture({1, 2}, picture);
        neutrino::draw_picture({0, 0, 4, 4}, picture);
        neutrino::draw_picture({0, 0, 4, 4}, picture, neutrino::fit_mode::aspect, {.flip = neutrino::flip_mode::vertical});
        neutrino::draw_line_aa({0, 0}, {5, 5});
        neutrino::draw_line_thick({0, 0}, {5, 5}, 2.0f);
        neutrino::draw_line_dashed({0, 0}, {5, 5}, 2, 1);
        neutrino::draw_line_dotted({0, 0}, {5, 5}, 2);
        neutrino::draw_arrow({0, 0}, {5, 5});
        neutrino::draw_cross({3, 3});
        neutrino::draw_triangle({0, 0}, {5, 0}, {0, 5});
        neutrino::draw_triangle_fill({0, 0}, {5, 0}, {0, 5}, sdlpp::colors::red);
    }

    [[maybe_unused]] void float_overloads_are_reachable(neutrino::atlas_address picture) {
        neutrino::draw_point(neutrino::render_pos{1.5f, 2.5f});
        neutrino::draw_line(neutrino::render_pos{0.5f, 0.f}, {5.f, 5.f});
        neutrino::draw_rect(neutrino::render_rect{0.5f, 0.5f, 4.f, 4.f});
        neutrino::draw_rect_fill(neutrino::render_rect{0.5f, 0.5f, 4.f, 4.f}, sdlpp::colors::red);
        neutrino::draw_circle(neutrino::render_pos{8.f, 8.f}, 3.5f);
        neutrino::draw_circle_fill(neutrino::render_pos{8.f, 8.f}, 3.5f, sdlpp::colors::red);
        neutrino::draw_picture(neutrino::render_pos{1.5f, 2.5f}, picture);
        neutrino::draw_picture(neutrino::render_rect{0.5f, 0.5f, 4.f, 4.f}, picture, neutrino::fit_mode::centre);
        const neutrino::render_pos a{0.5f, 0.5f};
        const neutrino::render_pos b{5.5f, 5.5f};
        neutrino::draw_line_aa(a, b, sdlpp::colors::red);
        neutrino::draw_line_thick(a, b, 2.0f);
        neutrino::draw_line_dashed(a, b, 2.0f, 1.0f, sdlpp::colors::red);
        neutrino::draw_line_dotted(a, b, 2.0f);
        neutrino::draw_arrow(a, b);
        neutrino::draw_arrow(a, b, 6.0f, 30.0f, sdlpp::colors::red);
        neutrino::draw_cross(a);
        neutrino::draw_cross(a, 4.0f, 1.0f, sdlpp::colors::red);
        neutrino::draw_triangle(a, b, neutrino::render_pos{0.5f, 5.5f});
        neutrino::draw_triangle_fill(a, b, neutrino::render_pos{0.5f, 5.5f}, sdlpp::colors::red);
    }

    // Restores the process-wide snapping policy when a test changes it.
    class snap_scope {
        public:
            explicit snap_scope(neutrino::pixel_snap mode) : m_prev(neutrino::get_pixel_snap()) {
                neutrino::set_pixel_snap(mode);
            }
            ~snap_scope() { neutrino::set_pixel_snap(m_prev); }
            snap_scope(const snap_scope&) = delete;
            snap_scope& operator=(const snap_scope&) = delete;

        private:
            neutrino::pixel_snap m_prev;
    };

    // An offscreen target drawn at a 4x render scale, like a 640x360 logical canvas in a larger
    // window. At 1:1 SDL's pixel-centre coverage rule makes a fractional edge indistinguishable from
    // a rounded one; at 4x, logical 10.25 lands on physical pixel 41 unsnapped and 40 snapped.
    class scaled_target {
        public:
            static constexpr float scale = 4.0f;

            scaled_target()
                : m_texture(make_texture()), m_scope(m_texture.bind(neutrino::colors::black)) {
                // Render scale has no engine API (presentation owns it); set it on the bound
                // target through the escape hatch.
                REQUIRE(SDL_SetRenderScale(raw(), scale, scale));
            }

            ~scaled_target() {
                SDL_SetRenderScale(raw(), 1.0f, 1.0f); // still bound: m_scope ends after this body
            }

            scaled_target(const scaled_target&) = delete;
            scaled_target& operator=(const scaled_target&) = delete;

            // True if the PHYSICAL pixel (x, y) of the target is lit (not the black background).
            [[nodiscard]] bool lit(int x, int y) {
                REQUIRE(SDL_SetRenderScale(raw(), 1.0f, 1.0f));
                const neutrino::image frame = neutrino::get_renderer().read_pixels().value();
                REQUIRE(SDL_SetRenderScale(raw(), scale, scale));
                const auto px = frame.get_pixel(x, y);
                REQUIRE(px.has_value());
                return px->r != 0 || px->g != 0 || px->b != 0;
            }

        private:
            [[nodiscard]] static neutrino::texture make_texture() {
                auto t = neutrino::texture::create(neutrino::dim{64, 64}, neutrino::texture_access::target);
                REQUIRE(t.has_value());
                return std::move(*t);
            }

            [[nodiscard]] static SDL_Renderer* raw() { return neutrino::get_renderer().get(); }

            neutrino::texture m_texture;
            neutrino::renderer_target_scope m_scope; // declared after m_texture: unbinds before it is destroyed
    };

    // Upload one picture and register a sheet over it; it stays until the application ends.
    [[nodiscard]] neutrino::sprite_visual_ref register_picture(const neutrino::image& picture) {
        neutrino::image_atlas pictures = neutrino::build_atlas(picture);
        neutrino::sprite_sheet sheet(pictures.id());
        const neutrino::dim size = pictures.picture_size(0);
        sheet.add_visual(neutrino::sprite_visual{.texture_rect = {0, 0, size.width, size.height}});
        neutrino::register_atlas(std::move(pictures), neutrino::atlas_texture_format::rgba);
        return neutrino::visual_ref(neutrino::register_sprite_sheet(std::move(sheet)), 0);
    }

    [[nodiscard]] neutrino::sprite_visual_ref white_square_sprite() {
        auto surface = sdlpp::surface::create_rgb(4, 4, sdlpp::pixel_format_enum::RGBA8888);
        REQUIRE(surface.has_value());
        REQUIRE(surface->fill(sdlpp::colors::white).has_value());
        return register_picture(*surface);
    }

    constexpr int side = 64;

    // What @p draw draws into a black side x side target, read back once it is no longer bound.
    [[nodiscard]] neutrino::image drawn(const std::function <void()>& draw) {
        auto t = neutrino::texture::create(neutrino::dim{side, side}, neutrino::texture_access::target);
        REQUIRE(t.has_value());
        {
            auto scope = t->bind(neutrino::colors::black);
            draw();
        }
        return t->to_image();
    }

    [[nodiscard]] neutrino::color at(const neutrino::image& frame, int x, int y) {
        const auto px = frame.get_pixel(x, y);
        REQUIRE(px.has_value());
        return *px;
    }

    [[nodiscard]] bool any_lit(const neutrino::image& frame) {
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) {
                const neutrino::color c = at(frame, x, y);
                if ((c.r | c.g | c.b) != 0) {
                    return true;
                }
            }
        }
        return false;
    }

    [[nodiscard]] bool same_frames(const neutrino::image& a, const neutrino::image& b) {
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) {
                const neutrino::color p = at(a, x, y);
                const neutrino::color q = at(b, x, y);
                if (p.r != q.r || p.g != q.g || p.b != q.b || p.a != q.a) {
                    return false;
                }
            }
        }
        return true;
    }
}

TEST_SUITE("neutrino::video::draw") {
    TEST_CASE("the integer draw helpers draw what their render_pos forms draw") {
        neutrino::test::test_application test_app("Video draw integer forms");
        using neutrino::render_pos;
        using neutrino::render_rect;

        sdlpp::color red = sdlpp::colors::red;
        CHECK_DRAWS(neutrino::set_draw_color(red));

        const auto current = neutrino::get_draw_color();
        CHECK(current.r == red.r);
        CHECK(current.g == red.g);
        CHECK(current.b == red.b);

        // Each pair is drawn into fresh targets and compared pixel for pixel. Nothing is
        // symmetric, so swapped x and y, or width and height, show; the forms given a colour get
        // one other than the painter's red, so a colour that is not passed on shows too.
        const auto same = [](const std::function <void()>& as_int, const std::function <void()>& as_render) {
            const neutrino::image want = drawn(as_render);
            CHECK(any_lit(want));
            CHECK(same_frames(drawn(as_int), want));
        };
        same([] { neutrino::draw_point(10, 21); }, [] { neutrino::draw_point(render_pos{10, 21}); });
        same([] { neutrino::draw_point(15, 26, sdlpp::colors::green); },
             [] { neutrino::draw_point(render_pos{15, 26}, sdlpp::colors::green); });
        same([] { neutrino::draw_line(3, 5, 50, 20); },
             [] { neutrino::draw_line(render_pos{3, 5}, render_pos{50, 20}); });
        same([] { neutrino::draw_line(10, 2, 12, 40, sdlpp::colors::blue); },
             [] { neutrino::draw_line(render_pos{10, 2}, render_pos{12, 40}, sdlpp::colors::blue); });
        // The rectangle forms take two corners, either way round.
        same([] { neutrino::draw_rect(10, 12, 40, 30); }, [] { neutrino::draw_rect(render_rect{10, 12, 30, 18}); });
        same([] { neutrino::draw_rect(45, 33, 5, 7, sdlpp::colors::white); },
             [] { neutrino::draw_rect(render_rect{5, 7, 40, 26}, sdlpp::colors::white); });
        same([] { neutrino::draw_rect_fill(15, 11, 45, 29); },
             [] { neutrino::draw_rect_fill(render_rect{15, 11, 30, 18}); });
        same([] { neutrino::draw_rect_fill(40, 50, 8, 3, sdlpp::colors::yellow); },
             [] { neutrino::draw_rect_fill(render_rect{8, 3, 32, 47}, sdlpp::colors::yellow); });
        same([] { neutrino::draw_circle(30, 22, 10); }, [] { neutrino::draw_circle(render_pos{30, 22}, 10.0f); });
        same([] { neutrino::draw_circle(22, 35, 7, sdlpp::colors::cyan); },
             [] { neutrino::draw_circle(render_pos{22, 35}, 7.0f, sdlpp::colors::cyan); });
        same([] { neutrino::draw_circle_fill(35, 28, 9); },
             [] { neutrino::draw_circle_fill(render_pos{35, 28}, 9.0f); });
        same([] { neutrino::draw_circle_fill(25, 40, 12, sdlpp::colors::yellow); },
             [] { neutrino::draw_circle_fill(render_pos{25, 40}, 12.0f, sdlpp::colors::yellow); });
        same([] { neutrino::draw_arrow(neutrino::point{2, 5}, neutrino::point{40, 30}); },
             [] { neutrino::draw_arrow(render_pos{2, 5}, render_pos{40, 30}); });
        same([] { neutrino::draw_cross(neutrino::point{20, 30}, 7, sdlpp::colors::cyan); },
             [] { neutrino::draw_cross(render_pos{20, 30}, 7.0f, sdlpp::colors::cyan); });
        same([] { neutrino::draw_triangle(3, 4, 50, 12, 20, 45); },
             [] { neutrino::draw_triangle(render_pos{3, 4}, render_pos{50, 12}, render_pos{20, 45}); });
        same([] { neutrino::draw_triangle({5, 2}, {40, 30}, {12, 50}, sdlpp::colors::green); },
             [] {
                 neutrino::draw_triangle(render_pos{5, 2}, render_pos{40, 30}, render_pos{12, 50},
                                         sdlpp::colors::green);
             });
        same([] { neutrino::draw_triangle(5, 2, 40, 30, 12, 50, sdlpp::colors::green); },
             [] { neutrino::draw_triangle(neutrino::point{5, 2}, neutrino::point{40, 30}, neutrino::point{12, 50},
                                          sdlpp::colors::green); });
        same([] { neutrino::draw_triangle_fill(3, 4, 50, 12, 20, 45); },
             [] { neutrino::draw_triangle_fill(render_pos{3, 4}, render_pos{50, 12}, render_pos{20, 45}); });
        same([] { neutrino::draw_triangle_fill({5, 2}, {40, 30}, {12, 50}, sdlpp::colors::blue); },
             [] { neutrino::draw_triangle_fill(render_pos{5, 2}, render_pos{40, 30}, render_pos{12, 50},
                                               sdlpp::colors::blue); });
        same([] { neutrino::draw_triangle_fill(5, 2, 40, 30, 12, 50, sdlpp::colors::blue); },
             [] { neutrino::draw_triangle_fill(neutrino::point{5, 2}, neutrino::point{40, 30}, neutrino::point{12, 50},
                                               sdlpp::colors::blue); });
        // The render forms round their corners to whole pixels.
        same([] { neutrino::draw_triangle_fill({2, 4}, {41, 30}, {12, 50}); },
             [] {
                 neutrino::draw_triangle_fill(render_pos{2.4f, 3.6f}, render_pos{40.5f, 30.2f},
                                              render_pos{11.6f, 50.4f});
             });
    }

    TEST_CASE("a triangle draws each of its pixels once, its fill over all its outline's") {
        neutrino::test::test_application test_app("Video draw triangles");
        using neutrino::detail::drawing::corner_pixel;
        using neutrino::detail::drawing::pixel_run;
        using neutrino::detail::drawing::triangle_part;
        const neutrino::color half_white{255, 255, 255, 128};
        const auto check = [&](triangle_part part, const std::function <void()>& draw) {
            // Half-transparent white on black: a pixel drawn once is half grey, one drawn twice lighter.
            const neutrino::image frame = drawn(draw);
            std::vector <pixel_run> runs;
            neutrino::detail::drawing::triangle_runs({corner_pixel{-6, 3}, corner_pixel{70, 20}, corner_pixel{9, 57}},
                                                     part, neutrino::rect{0, 0, side, side}, runs);
            std::vector <bool> expected(static_cast <std::size_t>(side * side), false);
            for (const pixel_run& r : runs) {
                for (int x = r.first; x <= r.last; ++x) {
                    expected[static_cast <std::size_t>(r.y * side + x)] = true;
                }
            }
            const neutrino::color once = at(frame, 9, 57); // a corner: on the outline and in the fill
            CHECK(once.r > 100);
            CHECK(once.r < 160);
            int lit = 0;
            for (int y = 0; y < side; ++y) {
                for (int x = 0; x < side; ++x) {
                    const neutrino::color c = at(frame, x, y);
                    const bool drawn_here = (c.r | c.g | c.b) != 0;
                    CHECK(drawn_here == expected[static_cast <std::size_t>(y * side + x)]);
                    if (drawn_here) {
                        CHECK(c.r == once.r);
                        ++lit;
                    }
                }
            }
            return lit;
        };
        // Off the target on the left and the right: what is on it is drawn.
        const int fill = check(triangle_part::fill, [&] {
            neutrino::draw_triangle_fill({-6, 3}, {70, 20}, {9, 57}, half_white);
        });
        neutrino::set_draw_color(half_white);
        const int outline = check(triangle_part::outline, [] { neutrino::draw_triangle({-6, 3}, {70, 20}, {9, 57}); });
        CHECK(outline < fill);
        CHECK_THROWS_WITH(drawn([] {
                              neutrino::draw_triangle(neutrino::render_pos{1, 1}, neutrino::render_pos{5, 1},
                                                      neutrino::render_pos{std::numeric_limits <float>::infinity(), 5});
                          }),
                          doctest::Contains("not finite"));
    }

    TEST_CASE("a sprite rotation that is not finite is refused") {
        neutrino::test::test_application app("Sprite rotation refusal");
        const auto sprite = white_square_sprite();
        CHECK_THROWS_WITH(neutrino::draw_sprite(neutrino::point{20, 20}, sprite,
                                                {.rotation_degrees = std::numeric_limits <float>::infinity()}),
                          doctest::Contains("rotation must be finite"));
    }

    TEST_CASE("float rectangles reach SDL unrounded unless pixel_snap::logical") {
        neutrino::test::test_application app("Float draw test scaffolding");
        const neutrino::render_rect r{10.25f, 10.25f, 2.0f, 2.0f}; // physical [41, 49) at 4x

        SUBCASE("off: the fractional edge lands between logical pixels") {
            snap_scope snap(neutrino::pixel_snap::off);
            scaled_target target;
            CHECK_DRAWS(neutrino::draw_rect_fill(r, sdlpp::colors::red));
            CHECK_FALSE(target.lit(40, 40));
            CHECK(target.lit(41, 41));
            CHECK(target.lit(48, 48));
            CHECK_FALSE(target.lit(49, 49));
        }

        SUBCASE("logical: edges snap to whole logical pixels") {
            snap_scope snap(neutrino::pixel_snap::logical);
            scaled_target target;
            CHECK_DRAWS(neutrino::draw_rect_fill(r, sdlpp::colors::red)); // -> logical [10, 12)
            CHECK(target.lit(40, 40));
            CHECK(target.lit(47, 47));
            CHECK_FALSE(target.lit(48, 48));
        }
    }

    TEST_CASE("integer sprite positions draw identically under both snap policies") {
        neutrino::test::test_application app("Integer sprite test scaffolding");
        const auto sprite = white_square_sprite();

        for (const auto mode : {neutrino::pixel_snap::off, neutrino::pixel_snap::logical}) {
            CAPTURE(static_cast <int>(mode));
            snap_scope snap(mode);
            scaled_target target;
            CHECK_DRAWS(neutrino::draw_sprite(neutrino::point{10, 10}, sprite));
            CHECK_FALSE(target.lit(39, 39));
            CHECK(target.lit(40, 40));
            CHECK(target.lit(55, 55));
            CHECK_FALSE(target.lit(56, 56));
        }
    }

    TEST_CASE("the application applies its configured pixel_snap at startup") {
        neutrino::application_config cfg;
        cfg.title = "Pixel snap config";
        cfg.flags = sdlpp::window_flags::hidden;
        cfg.snap = neutrino::pixel_snap::logical;
        snap_scope restore(neutrino::pixel_snap::off);
        neutrino::test::test_application app(cfg);
        CHECK(neutrino::get_pixel_snap() == neutrino::pixel_snap::logical);
    }
}
