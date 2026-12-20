//
// Tests for a layer combined through mesh effects (painter.md §2.19, render_model.md R61): the
// grid laid where the flat settings put the layer, its size when unset, the effects after the
// flat settings and in order, the drawing (draw_mesh of the layer's texture, clamped), and the
// checks.
//
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <neutrino/scene/base_scene.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/painter/composition.hh>
#include <neutrino/video/painter/draw_mesh.hh>
#include <neutrino/video/painter/layer_ops.hh>
#include <neutrino/video/painter/mesh_effects.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/texture/texture.hh>

#include "scene/scene_context_access.hh"
#include "scene/scenes_manager.hh"
#include "services/service_locator.hh"
#include "video/painter/composite_draw.hh"
#include "video/painter/layer_stack.hh"
#include "test_application.hh"

using namespace neutrino;
using neutrino::detail::scene_context_access;

namespace {
    constexpr color RED{255, 0, 0, 255};
    constexpr color GREEN{0, 255, 0, 255};
    constexpr color BLUE{0, 0, 255, 255};
    constexpr color YELLOW{255, 255, 0, 255};
    constexpr color BLACK{0, 0, 0, 255};
    constexpr int side = 32; // the target, in pixels

    scenes_manager& empty_manager() {
        scenes_manager& mgr = service_locator::instance().get_scenes_manager();
        mgr.finish();
        REQUIRE(mgr.empty());
        return mgr;
    }

    // A target standing in for the window, black, read back as it is held (R49).
    [[nodiscard]] texture make_output() {
        auto out = texture::create(dim{side, side}, texture_access::target);
        REQUIRE(out.has_value());
        out->fill(colors::black);
        out->set_alpha_mode(alpha_mode::straight);
        return std::move(*out);
    }

    [[nodiscard]] color pixel_of(const image& img, int x, int y) {
        const auto px = img.get_pixel(x, y);
        REQUIRE(px.has_value());
        return color{px->r, px->g, px->b, 255};
    }

    // Pixels of @p a and @p b that differ by more than @p tolerance in any channel, alpha
    // included.
    [[nodiscard]] int differing(const image& a, const image& b, int tolerance = 0) {
        int n = 0;
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) {
                const auto p = a.get_pixel(x, y);
                const auto q = b.get_pixel(x, y);
                REQUIRE(p.has_value());
                REQUIRE(q.has_value());
                const auto off = [tolerance](std::uint8_t u, std::uint8_t v) {
                    return std::abs(int{u} - int{v}) > tolerance;
                };
                if (off(p->r, q->r) || off(p->g, q->g) || off(p->b, q->b) || off(p->a, q->a)) {
                    ++n;
                }
            }
        }
        return n;
    }

    // A full-screen scene whose layers the test declares and whose render() it writes.
    class layer_scene : public base_scene {
        public:
            [[nodiscard]] layer_id add(const layer_settings& s = {}) { return declare_layer(s); }
            [[nodiscard]] layer_style& style(layer_id id) { return style_of(id); }
            void compose_with(compositor c) { set_compositor(std::move(c)); }
            std::function <void()> draw;
            void fixed_update(sim_duration, const input_snapshot&) override {}
            void render() override {
                if (draw) {
                    draw();
                }
            }
            [[nodiscard]] scene_flags flags() const override { return scene_flags::hides_below; }
    };

    void paint(layer_id id, rect area, color c) {
        push_layer(id);
        set_draw_blend_mode(blend_mode::none);
        draw_rect_fill(area, c);
        pop_layer();
    }

    // Four quadrants and a bar across, so a misplaced or misread layer shows.
    void paint_pattern(layer_id id, int w, int h) {
        paint(id, rect{0, 0, w / 2, h / 2}, RED);
        paint(id, rect{w / 2, 0, w - w / 2, h / 2}, GREEN);
        paint(id, rect{0, h / 2, w / 2, h - h / 2}, BLUE);
        paint(id, rect{w / 2, h / 2, w - w / 2, h - h / 2}, YELLOW);
        paint(id, rect{w / 4, h / 4, w / 2, 2}, BLACK);
    }

    struct fixture {
        test::test_application app{"layer effects"};
        scenes_manager& mgr{empty_manager()};
        texture out{make_output()};
        renderer_target_scope binding{out.bind()};
        layer_scene* scene{nullptr};

        fixture() {
            auto owned = std::make_unique <layer_scene>();
            scene = owned.get();
            mgr.push_scene_sync(std::move(owned));
        }

        ~fixture() {
            mgr.finish();
        }

        image frame() {
            out.fill(colors::black);
            mgr.render();
            return out.to_image();
        }

        // The frame with the target presented as @p units render units, read back with the
        // presentation off: the target's own pixels, bars and all.
        image frame_presented(dim units, sdlpp::logical_presentation mode) {
            out.fill(colors::black);
            REQUIRE(get_renderer().set_logical_presentation(units.width, units.height, mode));
            mgr.render();
            REQUIRE(get_renderer().set_logical_presentation(0, 0, sdlpp::logical_presentation::disabled));
            return out.to_image();
        }
    };

    // What an effect was given: the grid's size and its corners, as they were.
    struct seen {
        int calls{0};
        int cols{0};
        int rows{0};
        std::vector <vertex> corners;

        [[nodiscard]] const vertex& at(int col, int row) const {
            return corners[static_cast <std::size_t>(row * (cols + 1) + col)];
        }
    };

    [[nodiscard]] mesh_effect record(seen& s) {
        return [&s](mesh_grid& g) {
            ++s.calls;
            s.cols = g.cols();
            s.rows = g.rows();
            const auto c = g.corners();
            s.corners.assign(c.begin(), c.end());
        };
    }

    // Moves every corner by (dx, dy): a value the scene keeps and changes.
    struct move_by {
        float dx{0.0f};
        float dy{0.0f};

        void operator()(mesh_grid& g) const {
            for (vertex& v : g.corners()) {
                v.position.x += dx;
                v.position.y += dy;
            }
        }
    };

    void check_corner(const vertex& v, float x, float y, float u, float vv) {
        CHECK(v.position.x == doctest::Approx(x).epsilon(1e-4));
        CHECK(v.position.y == doctest::Approx(y).epsilon(1e-4));
        CHECK(v.uv.u == doctest::Approx(u).epsilon(1e-4));
        CHECK(v.uv.v == doctest::Approx(vv).epsilon(1e-4));
    }
}

TEST_SUITE("neutrino::layer effects") {
    TEST_CASE("a layer's effects start on a grid laid where the flat settings put the layer") {
        fixture f;
        seen s;
        // The top-left, top-right and bottom-left corners: where they are, and what they show.
        const auto first_corners = [&](const layer_settings& settings) {
            const layer_id a = f.scene->add(settings);
            f.scene->style(a).effects = {record(s)};
            f.scene->draw = [&] { paint(a, rect{0, 0, 1, 1}, RED); };
            (void) f.frame();
            REQUIRE(s.calls == 1);
        };
        SUBCASE("in place: over the render area, showing all of the layer") {
            first_corners({});
            check_corner(s.at(0, 0), 0, 0, 0, 0);
            check_corner(s.at(s.cols, 0), side, 0, 1, 0);
            check_corner(s.at(0, s.rows), 0, side, 0, 1);
        }
        SUBCASE("onto a destination") {
            first_corners({.style = {.destination = render_rect{4, 6, 10, 12}}});
            check_corner(s.at(0, 0), 4, 6, 0, 0);
            check_corner(s.at(s.cols, 0), 14, 6, 1, 0);
            check_corner(s.at(0, s.rows), 4, 18, 0, 1);
        }
        SUBCASE("a source part, in render units for a layer that mirrors the canvas, onto a destination") {
            first_corners({.style = {.source = rect{8, 8, 16, 8}, .destination = render_rect{0, 0, 16, 8}}});
            check_corner(s.at(0, 0), 0, 0, 0.25f, 0.25f);
            check_corner(s.at(s.cols, 0), 16, 0, 0.75f, 0.25f);
            check_corner(s.at(0, s.rows), 0, 8, 0.25f, 0.5f);
        }
        SUBCASE("scaled about a pivot, then moved by the offset") {
            first_corners({.style = {.offset = render_delta{3, 5}, .scale = 0.5f, .pivot = render_delta{0, 0}}});
            check_corner(s.at(0, 0), 3, 5, 0, 0);
            check_corner(s.at(s.cols, 0), 19, 5, 1, 0);
            check_corner(s.at(0, s.rows), 3, 21, 0, 1);
        }
        SUBCASE("turned clockwise about the centre") {
            first_corners({.style = {.rotation_degrees = 90.0f}});
            check_corner(s.at(0, 0), side, 0, 0, 0);
            check_corner(s.at(s.cols, 0), side, side, 1, 0);
            check_corner(s.at(0, s.rows), 0, 0, 0, 1);
        }
        SUBCASE("flipped: the layer's left edge on the right") {
            first_corners({.style = {.flip = flip_mode::horizontal}});
            check_corner(s.at(0, 0), side, 0, 0, 0);
            check_corner(s.at(s.cols, 0), 0, 0, 1, 0);
        }
        SUBCASE("a layer with a size of its own, stretched over the render area") {
            first_corners({.size = dim{16, 8}});
            check_corner(s.at(0, 0), 0, 0, 0, 0);
            check_corner(s.at(s.cols, 0), side, 0, 1, 0);
            check_corner(s.at(0, s.rows), 0, side, 0, 1);
        }
        SUBCASE("every corner's colour is the tint, its alpha the opacity") {
            first_corners({.style = {.opacity = 0.5f, .tint = color{200, 100, 50, 255}}});
            for (const vertex& v : s.corners) {
                CHECK(v.color == color{200, 100, 50, 128});
            }
        }
    }

    TEST_CASE("with letterbox bars the grid covers the picture, in render units, not the bars") {
        fixture f;
        // 32×32 pixels, 16×8 render units: the picture in the rows 8..23, two pixels per unit.
        REQUIRE(get_renderer().set_logical_presentation(16, 8, sdlpp::logical_presentation::letterbox));
        seen s;
        const layer_id a = f.scene->add();
        f.scene->style(a).effects = {record(s)};
        f.scene->draw = [&] { paint(a, rect{0, 0, 16, 8}, RED); };
        (void) f.frame();
        REQUIRE(get_renderer().set_logical_presentation(0, 0, sdlpp::logical_presentation::disabled));
        REQUIRE(s.calls == 1);
        check_corner(s.at(0, 0), 0, 0, 0, 0.25f);
        check_corner(s.at(s.cols, 0), 16, 0, 1, 0.25f);
        check_corner(s.at(0, s.rows), 0, 8, 0, 0.75f);
    }

    TEST_CASE("under an overscan or an integer scale the grid covers the whole render area, past what the layer holds") {
        // A layer that mirrors the target holds only the pixels the target shows; its grid is
        // laid over the render area all the same, as a layer with a size of its own is.
        const auto first_corners = [](int units_w, int units_h, sdlpp::logical_presentation mode) {
            fixture f;
            seen s;
            const layer_id a = f.scene->add();
            f.scene->style(a).effects = {record(s)};
            f.scene->draw = [&] { paint(a, rect{0, 0, units_w, units_h}, RED); };
            (void) f.frame_presented(dim{units_w, units_h}, mode);
            REQUIRE(s.calls == 1);
            return s;
        };
        SUBCASE("an overscan: 16 × 8 units, four pixels each, of which columns 4 to 12 are shown") {
            const seen s = first_corners(16, 8, sdlpp::logical_presentation::overscan);
            check_corner(s.at(0, 0), 0, 0, -0.5f, 0);
            check_corner(s.at(s.cols, 0), 16, 0, 1.5f, 0);
            check_corner(s.at(0, s.rows), 0, 8, -0.5f, 1);
        }
        SUBCASE("an integer scale on a smaller target: 64 × 64 units at 1:1, of which 16 to 48 are shown") {
            const seen s = first_corners(64, 64, sdlpp::logical_presentation::integer_scale);
            check_corner(s.at(0, 0), 0, 0, -0.5f, -0.5f);
            check_corner(s.at(s.cols, 0), 64, 0, 1.5f, -0.5f);
            check_corner(s.at(0, s.rows), 0, 64, -0.5f, 1.5f);
        }
    }

    TEST_CASE("one effect moves a layer that mirrors the target and one with a size of its own alike, "
              "under any presentation") {
        // The same wave in both styles, each layer over the whole render area: their grids,
        // unset, and their corners after the wave are the same, in render units.
        const auto alike = [](int units_w, int units_h, std::optional <sdlpp::logical_presentation> mode) {
            fixture f;
            seen mirrored;
            seen own;
            const layer_id a = f.scene->add();
            const layer_id b = f.scene->add({.size = dim{units_w, units_h}});
            const wave_horizontal wave{.amplitude = 1.5f, .frequency = 3.0f, .phase = 0.3f};
            f.scene->style(a).effects = {wave, record(mirrored)};
            f.scene->style(b).effects = {wave, record(own)};
            f.scene->draw = [&] {
                paint(a, rect{0, 0, 1, 1}, RED);
                paint(b, rect{0, 0, 1, 1}, GREEN);
            };
            if (mode) {
                (void) f.frame_presented(dim{units_w, units_h}, *mode);
            } else {
                (void) f.frame();
            }
            REQUIRE(mirrored.calls == 1);
            REQUIRE(own.calls == 1);
            CHECK(mirrored.cols == own.cols);
            CHECK(mirrored.rows == own.rows);
            REQUIRE(mirrored.corners.size() == own.corners.size());
            for (std::size_t i = 0; i < own.corners.size(); ++i) {
                CHECK(mirrored.corners[i].position.x == doctest::Approx(own.corners[i].position.x).epsilon(1e-4));
                CHECK(mirrored.corners[i].position.y == doctest::Approx(own.corners[i].position.y).epsilon(1e-4));
            }
        };
        SUBCASE("no presentation") { alike(side, side, std::nullopt); }
        SUBCASE("letterbox bars") { alike(16, 8, sdlpp::logical_presentation::letterbox); }
        SUBCASE("an overscan") { alike(16, 8, sdlpp::logical_presentation::overscan); }
        SUBCASE("an integer scale on a smaller target") { alike(64, 64, sdlpp::logical_presentation::integer_scale); }
        SUBCASE("an integer scale on a target smaller one way only") {
            alike(16, 64, sdlpp::logical_presentation::integer_scale);
        }
    }

    TEST_CASE("under an overscan the cells laid past what the layer holds are not drawn") {
        // 16 × 8 units, four pixels each, of which columns 4 to 12 are shown: red left of the
        // middle, green right of it. Moved 6 units right, the grid's columns 0 to 16 land on 6
        // to 22, the shown part on 10 to 18: columns 6 to 10 of the target show the cells laid
        // past what the layer holds, and nothing is drawn there.
        fixture f;
        const layer_id a = f.scene->add();
        f.scene->draw = [&] {
            paint(a, rect{0, 0, 8, 8}, RED);
            paint(a, rect{8, 0, 8, 8}, GREEN);
        };
        f.scene->style(a).effects = {move_by{.dx = 6.0f}};
        const image shot = f.frame_presented(dim{16, 8}, sdlpp::logical_presentation::overscan);
        for (int y : {0, 16, 31}) {
            CHECK(pixel_of(shot, 10, y) == BLACK);  // laid at column 0.6: not held
            CHECK(pixel_of(shot, 22, y) == BLACK);  // laid at column 3.6: not held
            CHECK(pixel_of(shot, 25, y) == RED);    // laid at column 4.4: held
        }
    }

    TEST_CASE("under an overscan a point an effect moves past the layer's edge still shows the edge") {
        // The cut is by where the cells were laid, not by what the effects make them show: a
        // corner pointed a quarter of the texture past its edge shows the edge stretched, as
        // without an overscan. 16 × 8 units, four pixels each, of which columns 4 to 12 are
        // shown: the texture's pixel x shows column 4 + x / 4.
        fixture f;
        const layer_id a = f.scene->add();
        f.scene->draw = [&] {
            paint(a, rect{0, 0, 8, 8}, RED);
            paint(a, rect{8, 0, 8, 8}, GREEN);
            paint(a, rect{4, 0, 1, 8}, BLUE);         // the texture's pixels 0 to 3
            paint(a, rect{11, 0, 1, 8}, YELLOW);      // its pixels 28 to 31
        };
        const auto shifted = [&](float du) {
            f.scene->style(a).effects = {[du](mesh_grid& g) {
                for (vertex& v : g.corners()) {
                    v.uv.u += du;
                }
            }};
            return f.frame_presented(dim{16, 8}, sdlpp::logical_presentation::overscan);
        };
        SUBCASE("a quarter to the left: the left edge") {
            const image shot = shifted(-0.25f);
            for (int y : {0, 16, 31}) {
                CHECK(pixel_of(shot, 1, y) == BLUE);  // shows u -0.20: the edge's column
                CHECK(pixel_of(shot, 7, y) == BLUE);  // shows u -0.02
                CHECK(pixel_of(shot, 10, y) == BLUE); // shows u 0.08: the edge's own column
                CHECK(pixel_of(shot, 20, y) == RED);  // shows u 0.39
                CHECK(pixel_of(shot, 30, y) == GREEN);// shows u 0.70
            }
        }
        SUBCASE("a quarter to the right: the right edge, and the cells cut at the left show what they point at") {
            const image shot = shifted(0.25f);
            for (int y : {0, 16, 31}) {
                CHECK(pixel_of(shot, 1, y) == RED);     // shows u 0.30, in a cell cut at the target's edge
                CHECK(pixel_of(shot, 14, y) == GREEN);  // shows u 0.70
                CHECK(pixel_of(shot, 20, y) == YELLOW); // shows u 0.89: the edge's own column
                CHECK(pixel_of(shot, 30, y) == YELLOW); // shows u 1.20: the edge's column
            }
        }
    }

    TEST_CASE("under an overscan or an integer scale, an effect that changes nothing draws the quad's pixels") {
        // Red then green, split off the middle of the part shown, so the picture squeezed into
        // part of its place looks different: drawn whole, scaled, turned, or stretched onto a
        // destination.
        const auto same = [](int units_w, int units_h, sdlpp::logical_presentation mode, layer_style style) {
            fixture f;
            const layer_id a = f.scene->add();
            const int split = units_w * 7 / 16;
            f.scene->draw = [&] {
                paint(a, rect{0, 0, split, units_h}, RED);
                paint(a, rect{split, 0, units_w - split, units_h}, GREEN);
            };
            f.scene->style(a) = style;
            const image quad = f.frame_presented(dim{units_w, units_h}, mode);
            style.effects = {[](mesh_grid&) {}};
            style.grid = grid_size{4, 4};
            f.scene->style(a) = style;
            CHECK(differing(quad, f.frame_presented(dim{units_w, units_h}, mode)) == 0);
        };
        constexpr auto overscan = sdlpp::logical_presentation::overscan;
        SUBCASE("an overscan, scaled") { same(16, 8, overscan, {.scale = 0.5f}); }
        SUBCASE("an overscan, scaled and turned a half turn") {
            same(16, 8, overscan, {.scale = 0.5f, .rotation_degrees = 180.0f});
        }
        SUBCASE("an overscan, stretched onto a destination") {
            same(16, 8, overscan, {.destination = render_rect{6, 2, 4, 4}});
        }
        SUBCASE("an integer scale on a smaller target, scaled") {
            same(64, 64, sdlpp::logical_presentation::integer_scale, {.scale = 0.5f});
        }
    }

    TEST_CASE("under an overscan a layer's picture on a destination is the part it holds: the mouse maps through it") {
        // 16 × 8 units over 32 × 32 pixels, four each: the render area reaches 16 pixels past
        // either side.
        detail::pixel_mapping px;
        px.area = {-16.0f, 0.0f, 64.0f, 32.0f};
        px.scale_x = 4.0f;
        px.scale_y = 4.0f;
        px.units = dim{16, 8};
        const auto placed = detail::place_composited(dim{side, side}, {.destination = render_rect{6, 2, 4, 4}},
                                                     detail::in_place::mirrored, px);
        REQUIRE(placed.has_value());
        CHECK(placed->part.x == 0.0f);
        CHECK(placed->part.y == 0.0f);
        CHECK(placed->part.w == static_cast <float>(side));
        CHECK(placed->part.h == static_cast <float>(side));
        // The destination's top-left, pixel (8, 8), shows the texture's.
        const fpoint top_left = detail::texture_point(*placed, fpoint{8.0f, 8.0f});
        CHECK(top_left.x == doctest::Approx(0.0f));
        CHECK(top_left.y == doctest::Approx(0.0f));
    }

    TEST_CASE("an unset grid is sized from the layer's larger side; a set one is used as given") {
        fixture f;
        seen s;
        const layer_id a = f.scene->add();
        f.scene->draw = [&] { paint(a, rect{0, 0, 1, 1}, RED); };
        const auto cells = [&](const layer_style& style) {
            f.scene->style(a) = style;
            f.scene->style(a).effects = {record(s)};
            (void) f.frame();
            REQUIRE(s.calls > 0);
            return std::pair{s.cols, s.rows};
        };
        CHECK(cells({}) == std::pair{9, 9});                                            // 32 units: at least 9
        CHECK(cells({.destination = render_rect{0, 0, 640, 64}}) == std::pair{21, 21});        // ceil(9 × √5)
        CHECK(cells({.destination = render_rect{0, 0, 64, 640}}) == std::pair{21, 21});        // the larger side
        CHECK(cells({.scale = 2.0f, .destination = render_rect{0, 0, 320, 16}}) == std::pair{21, 21}); // as scaled
        CHECK(cells({.rotation_degrees = 90.0f, .destination = render_rect{0, 0, 640, 16}}) == std::pair{21, 21});
        CHECK(cells({.destination = render_rect{0, 0, 100000, 4}}) == std::pair{252, 252});    // ceil(251.6)
        CHECK(cells({.destination = render_rect{0, 0, 200000, 4}}) == std::pair{256, 256});    // at most 256
        CHECK(cells({.grid = grid_size{3, 5}}) == std::pair{3, 5});
        SUBCASE("the same as the layer turns or moves, at a side where the rule steps") {
            // 128 units: 9 cells, and 10 just above. Measured from turned corners, float error
            // put some angles and places above.
            for (int angle = 0; angle < 360; ++angle) {
                CAPTURE(angle);
                CHECK(cells({.rotation_degrees = static_cast <float>(angle), .destination = render_rect{0, 0, 128, 8}})
                      == std::pair{9, 9});
            }
            // 15 render units over 32 pixels: 2.13 pixels a unit.
            REQUIRE(get_renderer().set_logical_presentation(15, 15, sdlpp::logical_presentation::letterbox));
            std::vector <std::pair <int, int>> found;
            for (int x = -64; x < 64; ++x) {
                found.push_back(cells({.offset = render_delta{static_cast <float>(x), 3},
                                       .destination = render_rect{0, 0, 128, 8}}));
            }
            REQUIRE(get_renderer().set_logical_presentation(0, 0, sdlpp::logical_presentation::disabled));
            for (std::size_t i = 0; i < found.size(); ++i) {
                CAPTURE(i);
                CHECK(found[i] == std::pair{9, 9});
            }
        }
        SUBCASE("in render units, not pixels") {
            // Two pixels per render unit: 1280 pixels would be 29 cells.
            REQUIRE(get_renderer().set_logical_presentation(16, 16, sdlpp::logical_presentation::letterbox));
            const auto found = cells({.destination = render_rect{0, 0, 640, 4}});
            REQUIRE(get_renderer().set_logical_presentation(0, 0, sdlpp::logical_presentation::disabled));
            CHECK(found == std::pair{21, 21});
        }
    }

    TEST_CASE("a layer drawn through its effects is draw_mesh of its texture onto that rectangle") {
        fixture f;
        const layer_id a = f.scene->add({.size = dim{16, 16}});
        f.scene->draw = [&] { paint_pattern(a, 16, 16); };
        // The layer through its style, then the same drawn by a compositor with draw_mesh.
        const auto both = [&](const layer_style& style, const render_rect& dst, const mesh_params& params) {
            f.scene->style(a) = style;
            const image through_style = f.frame();
            f.scene->style(a) = {};
            f.scene->compose_with([&](composition& c) {
                const texture* t = c.texture(a);
                REQUIRE(t != nullptr);
                set_draw_blend_mode(style.blend); // draw_mesh blends as the painter does
                draw_mesh(dst, *t, std::span <const mesh_effect>(style.effects), params);
            });
            const image through_mesh = f.frame();
            f.scene->compose_with(default_compositor);
            CHECK(differing(through_style, through_mesh) == 0);
        };
        SUBCASE("in place, on the default grid of cells at fractional places, unchanged") {
            // Cells that stay rectangles: each triangle drawn on its own, as draw_mesh draws them.
            both({.effects = {[](mesh_grid&) {}}}, render_rect{0, 0, side, side}, {});
        }
        SUBCASE("in place, waved") {
            both({.effects = {wave_horizontal{.amplitude = 3.0f, .frequency = 1.5f}}, .grid = grid_size{4, 12}},
                 render_rect{0, 0, side, side}, {.grid = {4, 12}});
        }
        SUBCASE("a source part onto a destination, skewed, tinted and half opaque") {
            both({.opacity = 0.5f, .tint = color{255, 128, 255, 255}, .source = rect{4, 0, 12, 16},
                  .destination = render_rect{2, 4, 24, 20}, .effects = {skew_horizontal{.angle = 20.0f}}},
                 render_rect{2, 4, 24, 20}, {.tint = color{255, 128, 255, 128}, .source = rect{4, 0, 12, 16}});
        }
        SUBCASE("added, and turned in 3-D") {
            both({.blend = blend_mode::add, .effects = {rotate_3d{.yaw = 40.0f, .shade = 0.5f}}},
                 render_rect{0, 0, side, side}, {});
        }
    }

    TEST_CASE("an effect that changes nothing draws the layer where its flat settings alone do, on a grid of "
              "whole cells") {
        fixture f;
        const layer_id a = f.scene->add({.size = dim{16, 16}});
        f.scene->draw = [&] { paint_pattern(a, 16, 16); };
        const auto same = [&](const layer_style& style) {
            f.scene->style(a) = style;
            const image quad = f.frame();
            // 4 × 4 cells of 4 × 4 texels: every cell's edge on a whole pixel, where a triangle
            // samples as a copy does.
            f.scene->style(a).effects = {[](mesh_grid&) {}};
            f.scene->style(a).grid = grid_size{4, 4};
            const image mesh = f.frame();
            CHECK(differing(quad, mesh) == 0);
        };
        SUBCASE("in place") { same({}); }
        SUBCASE("moved and scaled about a pivot") {
            same({.offset = render_delta{4, -2}, .scale = layer_scale{0.5f, 0.75f}, .pivot = render_delta{8, 8}});
        }
        SUBCASE("onto a destination, a part") {
            same({.source = rect{4, 4, 8, 8}, .destination = render_rect{6, 2, 16, 24}});
        }
        SUBCASE("flipped both ways") { same({.flip = flip_mode::horizontal | flip_mode::vertical}); }
        SUBCASE("turned a half turn") { same({.rotation_degrees = 180.0f}); }
        SUBCASE("tinted and half opaque") { same({.opacity = 0.5f, .tint = color{128, 255, 64, 255}}); }
    }

    TEST_CASE("over a layer below, each blend and opacity is the quad's, on a grid of whole cells") {
        fixture f;
        const layer_id below = f.scene->add();
        const layer_id a = f.scene->add({.size = dim{16, 16}});
        f.scene->draw = [&] {
            paint(below, rect{0, 0, side, side / 2}, color{200, 120, 40, 255});
            paint(below, rect{0, side / 2, side, side / 2}, color{60, 160, 220, 255});
            paint_pattern(a, 16, 16);
        };
        for (const blend_mode blend : {blend_mode::none, blend_mode::blend, blend_mode::add, blend_mode::mul,
                                       blend_mode::mod}) {
            for (const float opacity : {1.0f, 0.5f}) {
                CAPTURE(static_cast <int>(blend));
                CAPTURE(opacity);
                f.scene->style(a) = {.blend = blend, .opacity = opacity};
                const image quad = f.frame();
                f.scene->style(a).effects = {[](mesh_grid&) {}};
                f.scene->style(a).grid = grid_size{4, 4};
                const image mesh = f.frame();
                // Within 1: SDL's software renderer copies and draws triangles with blitters of
                // their own, which round mul apart (200 × 128 + 200 × 127 over 255 is 200 one
                // way, 100 + 99 the other). A wrong blend is tens off.
                CHECK(differing(quad, mesh, 1) == 0);
            }
        }
    }

    TEST_CASE("a source with no area, or not inside the layer, fails the frame, with effects or without") {
        // The frame with @p style on a layer of @p size (none: one that mirrors the target),
        // under @p units render units over the 32-pixel target (none: no presentation),
        // presented as @p mode.
        using presentation = sdlpp::logical_presentation;
        const auto combine = [](std::optional <dim> size, layer_style style, std::optional <dim> units,
                                presentation mode) {
            fixture f;
            const layer_id a = f.scene->add({.size = size});
            f.scene->style(a) = std::move(style);
            f.scene->draw = [&] { paint(a, rect{0, 0, 4, 4}, RED); };
            if (units) {
                REQUIRE(get_renderer().set_logical_presentation(units->width, units->height, mode));
            }
            struct presentation_off {
                ~presentation_off() {
                    (void) get_renderer().set_logical_presentation(0, 0, sdlpp::logical_presentation::disabled);
                }
            } const off;
            f.mgr.render();                    // drawn only: the check is in the drawing
        };
        const std::vector <mesh_effect> none;
        const std::vector <mesh_effect> one{[](mesh_grid&) {}};
        for (const auto& effects : {none, one}) {
            CAPTURE(effects.size());
            const auto refused = [&](std::optional <dim> size, rect source, std::optional <dim> units = {},
                                     presentation mode = presentation::letterbox) {
                CAPTURE(source.x);
                CAPTURE(source.y);
                CAPTURE(source.w);
                CAPTURE(source.h);
                CHECK_THROWS_WITH(combine(size,
                                          {.source = source, .destination = render_rect{0, 0, 16, 16},
                                           .effects = effects},
                                          units, mode),
                                  doctest::Contains("a layer's source part"));
            };
            const auto taken = [&](std::optional <dim> size, rect source, std::optional <dim> units = {},
                                   presentation mode = presentation::letterbox) {
                CAPTURE(source.x);
                CAPTURE(source.y);
                CAPTURE(source.w);
                CAPTURE(source.h);
                CHECK_NOTHROW(combine(size,
                                      {.source = source, .destination = render_rect{0, 0, 16, 16},
                                       .effects = effects},
                                      units, mode));
            };
            refused(std::nullopt, rect{0, 0, 0, 8});
            refused(std::nullopt, rect{0, 0, 8, 0});
            refused(std::nullopt, rect{8, 0, -4, 8});
            refused(dim{16, 16}, rect{8, 8, 9, 8});
            refused(dim{16, 16}, rect{-1, 0, 4, 4});
            refused(dim{16, 16}, rect{0, -1, 4, 4});
            taken(dim{16, 16}, rect{0, 0, 16, 16});
            taken(std::nullopt, rect{0, 0, side, side});
            refused(std::nullopt, rect{0, 0, side + 1, 4});
            // Under a presentation a layer that mirrors the target is its render area: 16 × 8.
            taken(std::nullopt, rect{0, 0, 16, 8}, dim{16, 8});
            refused(std::nullopt, rect{0, 0, 17, 8}, dim{16, 8});
            refused(std::nullopt, rect{0, 1, 16, 8}, dim{16, 8});
            // Under an overscan or an integer scale it holds only the part the target shows:
            // of 16 × 8 units, four pixels each, columns 4 to 12; of 64 × 64 at 1:1, 16 to 48
            // each way; of 9 × 3 at 32 / 3 pixels each, columns 3 to 6, and column 5's right
            // edge exactly on the texture's, which float pixels would put past it.
            taken(std::nullopt, rect{4, 0, 8, 8}, dim{16, 8}, presentation::overscan);
            refused(std::nullopt, rect{3, 0, 8, 8}, dim{16, 8}, presentation::overscan);
            refused(std::nullopt, rect{4, 0, 9, 8}, dim{16, 8}, presentation::overscan);
            refused(std::nullopt, rect{0, 0, 4, 8}, dim{16, 8}, presentation::overscan);
            taken(std::nullopt, rect{16, 16, 32, 32}, dim{64, 64}, presentation::integer_scale);
            refused(std::nullopt, rect{15, 16, 4, 4}, dim{64, 64}, presentation::integer_scale);
            refused(std::nullopt, rect{16, 16, 4, 33}, dim{64, 64}, presentation::integer_scale);
            taken(std::nullopt, rect{3, 0, 3, 3}, dim{9, 3}, presentation::overscan);
            taken(std::nullopt, rect{5, 0, 1, 3}, dim{9, 3}, presentation::overscan);
            refused(std::nullopt, rect{2, 0, 4, 3}, dim{9, 3}, presentation::overscan);
            refused(std::nullopt, rect{3, 0, 4, 3}, dim{9, 3}, presentation::overscan);
        }
    }

    TEST_CASE("a style with effects is not an identity copy: the base layer does not become the canvas") {
        CHECK(detail::is_identity_style({}));
        CHECK_FALSE(detail::is_identity_style({.effects = {[](mesh_grid&) {}}}));
    }

    TEST_CASE("the effects run after the flat settings, in order") {
        fixture f;
        seen before;
        seen after;
        const layer_id a = f.scene->add();
        f.scene->style(a) = {.offset = render_delta{2, 0},
                             .effects = {record(before), move_by{8.0f, 0.0f}, record(after)}};
        f.scene->draw = [&] { paint(a, rect{0, 0, 4, side}, RED); };
        const image img = f.frame();
        REQUIRE(before.calls == 1);
        REQUIRE(after.calls == 1);
        CHECK(before.at(0, 0).position.x == doctest::Approx(2.0f));      // the offset first
        CHECK(after.at(0, 0).position.x == doctest::Approx(10.0f));      // then the move
        CHECK(pixel_of(img, 9, 16) == BLACK);
        CHECK(pixel_of(img, 10, 16) == RED);
        CHECK(pixel_of(img, 13, 16) == RED);
        CHECK(pixel_of(img, 14, 16) == BLACK);
    }

    TEST_CASE("the layer's texture is clamped: a corner pointed past its edge shows the edge") {
        fixture f;
        const layer_id a = f.scene->add();
        f.scene->draw = [&] {
            paint(a, rect{0, 0, side / 2, side}, RED);
            paint(a, rect{side / 2, 0, side / 2, side}, GREEN);
        };
        // Every corner shows 0.4 further left: the left of the picture shows u below 0, which a
        // repeat would take from the green right half.
        f.scene->style(a).effects = {per_corner([](uv_pos, vertex& v) { v.uv.u -= 0.4f; })};
        const image img = f.frame();
        CHECK(pixel_of(img, 2, 16) == RED);     // u -0.32: the edge, not the right half
        CHECK(pixel_of(img, 30, 16) == GREEN);  // u 0.55
    }

    TEST_CASE("draw_layer with settings takes effects too: a compositor draws a layer twice, once bent") {
        fixture f;
        const layer_id a = f.scene->add();
        f.scene->draw = [&] { paint(a, rect{0, 0, 4, side}, RED); };
        f.scene->compose_with([&](composition& c) {
            c.draw_layer(a);
            c.draw_layer(a, layer_style{.effects = {move_by{16.0f, 0.0f}}});
        });
        const image img = f.frame();
        CHECK(pixel_of(img, 1, 16) == RED);
        CHECK(pixel_of(img, 8, 16) == BLACK);
        CHECK(pixel_of(img, 17, 16) == RED);
        CHECK(pixel_of(img, 21, 16) == BLACK);
    }

    TEST_CASE("the effects are values the scene owns: through std::ref they follow its changes") {
        fixture f;
        move_by shift{};
        const layer_id a = f.scene->add();
        f.scene->style(a).effects = {std::ref(shift)};
        f.scene->draw = [&] { paint(a, rect{0, 0, 4, side}, RED); };
        CHECK(pixel_of(f.frame(), 1, 16) == RED);
        shift.dx = 12.0f;
        const image img = f.frame();
        CHECK(pixel_of(img, 1, 16) == BLACK);
        CHECK(pixel_of(img, 13, 16) == RED);
    }

    TEST_CASE("a scale of 0 draws nothing and calls no effect") {
        fixture f;
        seen s;
        const layer_id a = f.scene->add({.style = {.scale = 0.0f}});
        f.scene->style(a).effects = {record(s)};
        f.scene->draw = [&] { paint(a, rect{0, 0, side, side}, RED); };
        CHECK(pixel_of(f.frame(), 16, 16) == BLACK);
        CHECK(s.calls == 0);
    }

    TEST_CASE("the mouse is mapped into the layer through the flat settings only") {
        fixture f;
        const layer_id a = f.scene->add({.style = {.offset = render_delta{4, 2}, .rotation_degrees = 30.0f}});
        f.scene->draw = [&] { paint(a, rect{0, 0, 1, 1}, RED); };
        (void) f.frame();
        const detail::layer_stack* stack = scene_context_access::layer_stack_of(f.scene);
        REQUIRE(stack != nullptr);
        const auto flat = stack->layer_point(a, fpoint{10.0f, 12.0f});
        f.scene->style(a).effects = {move_by{5.0f, 5.0f}};
        (void) f.frame();
        const auto bent = stack->layer_point(a, fpoint{10.0f, 12.0f});
        REQUIRE(flat.has_value());
        REQUIRE(bent.has_value());
        CHECK(bent->x == doctest::Approx(flat->x));
        CHECK(bent->y == doctest::Approx(flat->y));
    }

    TEST_CASE("an empty effect, a grid outside 1 to 256 or a corner not finite fails the frame") {
        SUBCASE("an empty effect") {
            fixture f;
            const layer_id a = f.scene->add();
            f.scene->style(a).effects = {mesh_effect{}};
            f.scene->draw = [&] { paint(a, rect{0, 0, 4, 4}, RED); };
            CHECK_THROWS_WITH(f.frame(), doctest::Contains("a layer's effect is empty"));
        }
        SUBCASE("a grid outside 1 to 256, checked with no effects too") {
            for (const grid_size g : {grid_size{0, 4}, grid_size{4, 0}, grid_size{257, 1}, grid_size{1, 257}}) {
                CAPTURE(g.cols);
                CAPTURE(g.rows);
                fixture f;
                const layer_id a = f.scene->add();
                f.scene->style(a).grid = g;
                f.scene->draw = [&] { paint(a, rect{0, 0, 4, 4}, RED); };
                CHECK_THROWS_WITH(f.frame(), doctest::Contains("a layer's grid is 1 to 256 cells each way"));
            }
        }
        SUBCASE("a corner not finite after the effects") {
            fixture f;
            const layer_id a = f.scene->add();
            f.scene->style(a).effects = {per_corner([](uv_pos, vertex& v) {
                v.position.x = std::numeric_limits <float>::quiet_NaN();
            })};
            f.scene->draw = [&] { paint(a, rect{0, 0, 4, 4}, RED); };
            CHECK_THROWS_WITH(f.frame(), doctest::Contains("a layer's effects left a corner that is not finite"));
        }
    }
}
