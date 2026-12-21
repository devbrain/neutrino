//
// Tests for the UI (render_model.md R59): a scene's UIs declared like layers, the input they
// take from the scene (events, the input snapshot, global actions), the mouse mapped through
// the UI's layer and scale, and Nuklear's commands drawn by the painter.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <array>
#include <functional>
#include <memory>
#include <new>
#include <numbers>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <nuklearpp/ui/keyboard.hh>
#include <sdlpp/events/events.hh>
#include <sdlpp/video/texture.hh>

#include <neutrino/input/action.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/ui/ui.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/painter/layer_ops.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/texture/screenshot.hh>
#include <neutrino/video/texture/texture.hh>

#include "scene/scenes_manager.hh"
#include "services/application_scoped.hh"
#include "services/service_access.hh"
#include "video/window_access.hh"
#include "services/service_locator.hh"
#include "test_application.hh"
#include "ui/ui_fonts.hh"
#include "ui/ui_images.hh"
#include "video/atlas/texture_registry.hh"
#include "video/text/fonts_manager.hh"

using namespace neutrino;

namespace {
    constexpr color RED{255, 0, 0, 255};
    constexpr color GREEN{0, 255, 0, 255};
    constexpr color BLUE{0, 0, 255, 255};
    constexpr color BLACK{0, 0, 0, 255};
    /// Nuklear's default window background (NK_COLOR_WINDOW).
    constexpr color WINDOW{45, 45, 45, 255};

    scenes_manager& empty_manager() {
        scenes_manager& mgr = service_locator::instance().get_scenes_manager();
        mgr.finish();
        REQUIRE(mgr.empty());
        return mgr;
    }

    [[nodiscard]] texture make_output(dim size) {
        auto out = texture::create(size, texture_access::target);
        REQUIRE(out.has_value());
        out->fill(colors::black);
        out->set_alpha_mode(alpha_mode::straight);
        return std::move(*out);
    }

    // ---- events -------------------------------------------------------------------------------

    /// A motion to (@p x, @p y) with the buttons @p held (SDL_BUTTON_LMASK, ...) down.
    [[nodiscard]] sdlpp::event motion(float x, float y, SDL_MouseButtonFlags held = 0) {
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_MOTION;
        e.motion.x = x;
        e.motion.y = y;
        e.motion.state = held;
        return sdlpp::event(e);
    }

    [[nodiscard]] sdlpp::event wheel(float x, float y) {
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_WHEEL;
        e.wheel.y = 1.0f;
        e.wheel.mouse_x = x;
        e.wheel.mouse_y = y;
        return sdlpp::event(e);
    }

    [[nodiscard]] sdlpp::event button(float x, float y, bool down, Uint8 which = SDL_BUTTON_LEFT) {
        SDL_Event e{};
        e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        e.button.button = which;
        e.button.down = down;
        e.button.clicks = 1;
        e.button.x = x;
        e.button.y = y;
        return sdlpp::event(e);
    }

    [[nodiscard]] sdlpp::event key_event(SDL_Scancode scan, SDL_Keycode code, bool down, SDL_Keymod mod = SDL_KMOD_NONE) {
        SDL_Event e{};
        e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.scancode = scan;
        e.key.key = code;
        e.key.down = down;
        e.key.mod = mod;
        return sdlpp::event(e);
    }

    /// An input method's composition (SDL_EVENT_TEXT_EDITING) or its candidates
    /// (SDL_EVENT_TEXT_EDITING_CANDIDATES), empty.
    [[nodiscard]] sdlpp::event composition_event(SDL_EventType type) {
        SDL_Event e{};
        e.type = type;
        if (type == SDL_EVENT_TEXT_EDITING) {
            e.edit.text = "";
        }
        return sdlpp::event(e);
    }

    [[nodiscard]] sdlpp::event text_event(const char* text) {
        SDL_Event e{};
        e.type = SDL_EVENT_TEXT_INPUT;
        e.text.text = text;
        return sdlpp::event(e);
    }

    // ---- the scene ----------------------------------------------------------------------------

    /// One window "W" at {0, 0, 24, 20} UI units without scroll bars, with a red cell drawn on
    /// its canvas at {6, 6, 4, 3}, and whatever the test adds.
    class window_view : public ui_view {
        public:
            void build(ui_frame& ui) override {
                ++builds;
                const nkx::context_ref ctx = ui;
                nkx_window(ctx, "W", nkx::rect{0, 0, 24, 20}, nkx::window_flags::no_scrollbar) {
                    nkx::canvas(ctx).fill_rect(nkx::rect{6, 6, 4, 3}, nk_rgb(255, 0, 0));
                    if (extra) {
                        extra(ui);
                    }
                }
            }

            int builds = 0;
            std::function <void(ui_frame&)> extra;
    };

    class ui_scene : public base_scene {
        public:
            explicit ui_scene(const ui_config& config = {.scale = 2.0f},
                              scene_flags flags = scene_flags::hides_below | scene_flags::pauses_below)
                : m_flags(flags) {
                m_ui = declare_ui(config);
                ui(m_ui).show(view);
            }

            void fixed_update(sim_duration, const input_snapshot& in) override {
                last_input = in;
            }

            void render() override {
                if (draw) {
                    draw();
                }
                if (inline_ui) {
                    WITH_UI(m_ui, frame) {
                        inline_ui(frame);
                    }
                }
            }

            void handle_event(const event& ev) override {
                events.push_back(ev.type());
            }

            void on_exit() override {
                if (exited) {
                    exited();
                }
            }

            [[nodiscard]] scene_flags flags() const override {
                return m_flags;
            }

            [[nodiscard]] ui_context& the_ui() { return ui(m_ui); }
            [[nodiscard]] ui_id id() const { return m_ui; }
            [[nodiscard]] ui_context& ui_of(ui_id id) { return ui(id); }
            [[nodiscard]] ui_id add_ui(const ui_config& config) { return declare_ui(config); }
            [[nodiscard]] layer_id add_layer(const layer_settings& s = {}) { return declare_layer(s); }
            [[nodiscard]] layer_style& style(layer_id lid) { return style_of(lid); }

            window_view view;
            std::vector <sdlpp::event_type> events;
            std::optional <input_snapshot> last_input;
            std::function <void()> draw;
            std::function <void(ui_frame&)> inline_ui;
            std::function <void()> exited;

        private:
            scene_flags m_flags;
            ui_id m_ui;
    };

    /// A 64×48 black target bound in place of the window, and a UI scene on an empty stack.
    struct fixture {
        test::test_application app{"ui"};
        scenes_manager& mgr{empty_manager()};
        texture out{make_output(dim{64, 48})};
        renderer_target_scope binding{out.bind()};
        ui_scene* scene{nullptr};

        explicit fixture(const ui_config& config = {.scale = 2.0f}) {
            auto owned = std::make_unique <ui_scene>(config);
            scene = owned.get();
            mgr.push_scene_sync(std::move(owned));
        }

        ~fixture() {
            mgr.finish();
        }

        void frame() {
            out.fill(colors::black);
            mgr.render();
        }

        [[nodiscard]] bool scene_got(sdlpp::event_type type) const {
            return std::ranges::find(scene->events, type) != scene->events.end();
        }

        void feed(const sdlpp::event& e) {
            mgr.handle_event(e);
        }

        [[nodiscard]] color at(int x, int y) const {
            const image img = out.to_image();
            const auto px = img.get_pixel(x, y);
            REQUIRE(px.has_value());
            return color{px->r, px->g, px->b, 255};
        }

        /// The snapshot the scene gets from @p in.
        [[nodiscard]] input_snapshot updated(const input_snapshot& in) {
            mgr.fixed_update(sim_duration{1.0f / 60.0f}, in);
            REQUIRE(scene->last_input.has_value());
            return *scene->last_input;
        }
    };

    /// An atlas of one @p size picture in @p c.
    [[nodiscard]] image_atlas solid_atlas(dim size, color c) {
        auto b = rgba_image_builder(size);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, c);
            }
        }
        return build_atlas(std::move(b).build());
    }

    /// solid_atlas(), uploaded with itself as its producer; its one picture is address(0).
    [[nodiscard]] atlas solid_picture(dim size, color c) {
        return atlas::create(solid_atlas(size, c), atlas_texture_format::rgba, texture_filter::nearest,
                             [size, c] { return solid_atlas(size, c); });
    }

    /// The fixture's 64×48 frames @p a and @p b hold the same pixels.
    [[nodiscard]] bool same_pixels(const image& a, const image& b) {
        for (int y = 0; y < 48; ++y) {
            for (int x = 0; x < 64; ++x) {
                const auto p = a.get_pixel(x, y);
                const auto q = b.get_pixel(x, y);
                REQUIRE(p.has_value());
                REQUIRE(q.has_value());
                if (p->r != q->r || p->g != q->g || p->b != q->b || p->a != q->a) {
                    return false;
                }
            }
        }
        return true;
    }

    /// Delivers the queued events (a pop_scene() request among them) as the main loop does.
    void deliver(scenes_manager& mgr) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            mgr.handle_event(sdlpp::event(ev));
        }
    }

    [[nodiscard]] input_snapshot left_pressed_at(float x, float y) {
        input_snapshot in;
        in.set_mouse(mouse_button::left, button_state{.pressed = true, .held = true});
        pointer_state p;
        p.window = window_pos{x, y};
        p.render = render_pos{x, y};
        p.on_screen = true;
        in.set_pointer(p);
        return in;
    }
}

TEST_SUITE("neutrino::ui") {
    TEST_CASE("declare_ui gives each UI a layer of its own; ui() reaches it; ids of other scenes fail") {
        fixture f;
        ui_scene& s = *f.scene;
        const ui_id second = s.add_ui({.scale = 1.0f});
        CHECK(second != s.id());
        CHECK(s.ui_of(second).layer() != s.the_ui().layer());
        CHECK(s.ui_of(second).scale() == doctest::Approx(1.0f));
        CHECK(s.the_ui().scale() == doctest::Approx(2.0f));
        CHECK_THROWS_WITH((void) s.ui_of(ui_id{}), doctest::Contains("a UI id that names no UI"));

        ui_scene other;
        CHECK_THROWS_WITH((void) s.ui_of(other.id()), doctest::Contains("is not one of this scene's"));
        CHECK_THROWS_WITH((void) other.add_ui({.scale = 0.0f}),
                          doctest::Contains("a UI's scale must be finite and positive"));
        CHECK_THROWS_WITH((void) other.add_ui({.scale = -1.0f}),
                          doctest::Contains("a UI's scale must be finite and positive"));
    }

    TEST_CASE("the views are built once per frame; frame() exists only while one is open") {
        fixture f;
        CHECK_THROWS_WITH((void) f.scene->the_ui().frame(),
                          doctest::Contains("a UI's frame is reached outside its build"));
        f.frame();
        CHECK(f.scene->view.builds == 1);
        f.frame();
        CHECK(f.scene->view.builds == 2);
        CHECK(f.scene->the_ui().shows(f.scene->view));
        f.scene->the_ui().close(f.scene->view);
        CHECK_FALSE(f.scene->the_ui().shows(f.scene->view));
        f.frame();
        CHECK(f.scene->view.builds == 2);
    }

    TEST_CASE("Nuklear's commands are drawn by the painter, scaled") {
        fixture f;
        f.frame();
        // The red cell {6, 6, 4, 3} at scale 2: pixels 12..19 × 12..17.
        CHECK(f.at(12, 12) == RED);
        CHECK(f.at(19, 17) == RED);
        CHECK(f.at(11, 12) == WINDOW);
        CHECK(f.at(20, 12) == WINDOW);
        CHECK(f.at(12, 18) == WINDOW);
        // The window {0, 0, 24, 20}: pixels 0..47 × 0..39; beside it, the scene's black.
        CHECK(f.at(0, 0) == WINDOW);
        CHECK(f.at(47, 39) == WINDOW);
        CHECK(f.at(48, 10) == BLACK);
        CHECK(f.at(10, 40) == BLACK);
    }

    TEST_CASE("a one-unit stroke is one unit wide inside its rectangle; a line runs through its units") {
        fixture f;
        f.scene->view.extra = [](ui_frame& ui) {
            const nkx::canvas c{nkx::context_ref(ui)};
            c.stroke_rect(nkx::rect{5, 5, 6, 5}, nk_rgb(0, 255, 0));
            c.line(nkx::point{14, 5}, nkx::point{17, 5}, nk_rgb(0, 0, 255));
        };
        f.frame();
        // {5, 5, 6, 5} at scale 2: pixels 10..21 × 10..19, its border two pixels wide.
        CHECK(f.at(10, 10) == GREEN);
        CHECK(f.at(11, 11) == GREEN);
        CHECK(f.at(21, 19) == GREEN);
        CHECK(f.at(20, 18) == GREEN);
        CHECK(f.at(9, 10) == WINDOW);
        CHECK(f.at(22, 10) == WINDOW);
        // Inside the border, the red cell drawn before it.
        CHECK(f.at(12, 12) == RED);
        // The line through units 14..17 of row 5: pixels 28..35 × 10..11.
        CHECK(f.at(28, 10) == BLUE);
        CHECK(f.at(35, 11) == BLUE);
        CHECK(f.at(27, 10) == WINDOW);
        CHECK(f.at(36, 10) == WINDOW);
        CHECK(f.at(30, 12) == WINDOW);
    }

    TEST_CASE("an arc's stroke lies inside the pie its fill covers, along the curve and both radii") {
        constexpr float pi = std::numbers::pi_v <float>;
        struct arc_case {
            float from;
            float to;
            float radius;
            float thickness;
        };
        const std::array <arc_case, 9> cases{{
            {0.0f, pi / 2.0f, 8.0f, 2.0f},     // a quarter
            {0.0f, 0.3f, 8.0f, 1.0f},          // a narrow slice
            {pi / 2.0f, 0.0f, 8.0f, 2.0f},     // a quarter, drawn the other way round
            {0.0f, 1.5f * pi, 8.0f, 2.0f},     // three quarters: a notch at the centre
            {0.0f, 6.1f, 8.0f, 1.0f},          // nearly whole
            {0.0f, 2.0f * pi, 8.0f, 2.0f},     // a whole turn
            {0.0f, pi / 2.0f, 3.0f, 4.0f},     // a border as thick as the pie: it fills it
            {0.0f, 2.0f * pi, 3.0f, 4.0f},     // ... the disc, for a whole turn
            {0.0f, 3.0f * pi, 3.0f, 4.0f},     // ... and for more
        }};
        for (const arc_case& a : cases) {
            CAPTURE(a.from);
            CAPTURE(a.to);
            fixture f;
            bool stroke = false;
            f.scene->view.extra = [&](ui_frame& ui) {
                const nkx::canvas c{nkx::context_ref(ui)};
                const nkx::point centre{12, 10};
                if (stroke) {
                    c.stroke_arc(centre, a.radius, a.from, a.to, nk_rgb(0, 255, 0), {.thickness = a.thickness});
                } else {
                    c.fill_arc(centre, a.radius, a.from, a.to, nk_rgb(0, 0, 255));
                }
            };
            f.frame();
            const image filled = f.out.to_image();
            stroke = true;
            f.frame();
            const image stroked = f.out.to_image();
            // The fill's and the stroke's curves are each within the curves' tolerance of the
            // circle, and the software renderer truncates vertices: the stroke may pass the
            // fill's curve by a pixel. Along the radii it stays inside.
            const auto in_fill = [&](int x, int y) {
                return x >= 0 && y >= 0 && x < 64 && y < 48 && filled.get_pixel(x, y)->b == 255;
            };
            const float cx = 24.0f;                // the canvas's (12, 10), in the window's content, at scale 2
            const float cy = 20.0f;
            int fill_pixels = 0;
            int stroke_pixels = 0;
            int outside = 0;
            for (int y = 0; y < 48; ++y) {
                for (int x = 0; x < 64; ++x) {
                    const bool in_stroke = stroked.get_pixel(x, y)->g == 255;
                    fill_pixels += in_fill(x, y) ? 1 : 0;
                    stroke_pixels += in_stroke ? 1 : 0;
                    if (!in_stroke || in_fill(x, y)) {
                        continue;
                    }
                    const float distance = std::hypot(static_cast <float>(x) + 0.5f - cx,
                                                      static_cast <float>(y) + 0.5f - cy);
                    const bool beside_fill = in_fill(x - 1, y) || in_fill(x + 1, y) || in_fill(x, y - 1) ||
                                             in_fill(x, y + 1) || in_fill(x - 1, y - 1) || in_fill(x + 1, y - 1) ||
                                             in_fill(x - 1, y + 1) || in_fill(x + 1, y + 1);
                    const bool on_curve = distance >= a.radius * 2.0f - 1.5f;
                    outside += beside_fill && on_curve ? 0 : 1;
                }
            }
            CHECK(stroke_pixels > 0);
            CHECK(outside == 0);
            if (a.thickness * 2.0f > a.radius) {
                CHECK(stroke_pixels == fill_pixels);
            }
        }
    }

    TEST_CASE("draw_in draws with the painter into the widget's cell, at once") {
        fixture f;
        std::optional <rect> cell;
        f.scene->view.extra = [&](ui_frame& ui) {
            const nkx::context_ref ctx = ui;
            nkx_row(ctx, 4.0f, 1, 6.0f) {
                const auto w = nkx::custom_widget(ctx);
                ui.draw_in(w, [&](const rect& r) {
                    cell = r;
                    draw_rect_fill(r, BLUE);
                });
            }
        };
        f.frame();
        REQUIRE(cell.has_value());
        CHECK(cell->w == 12);
        CHECK(cell->h == 8);
        // The first row of the window's content, from its padding (4, 4): pixels 8..19 × 8..15.
        CHECK(f.at(8, 8) == BLUE);
        CHECK(f.at(19, 15) == BLUE);
        CHECK(f.at(20, 8) == WINDOW);
    }

    TEST_CASE("draw_in's function in a view's build: the layer calls fail inside it") {
        fixture f;
        const layer_id other = f.scene->add_layer();
        bool ran = false;
        f.scene->view.extra = [&](ui_frame& ui) {
            const nkx::context_ref ctx = ui;
            nkx_row(ctx, 4.0f, 1) {
                ui.draw_in(nkx::custom_widget(ctx), [&](const rect&) {
                    ran = true;
                    CHECK_THROWS_WITH(push_layer(other), doctest::Contains("inside draw_in"));
                    CHECK_THROWS_WITH(pop_layer(), doctest::Contains("inside draw_in"));
                    CHECK_THROWS_WITH(clear(), doctest::Contains("inside draw_in"));
                    CHECK_THROWS_WITH((void) needs_redraw(other), doctest::Contains("inside draw_in"));
                });
            }
        };
        f.frame();
        CHECK(ran);
    }

    TEST_CASE("draw_in's function in render(): the cell only, without the scene's clip or layers") {
        fixture f;
        const layer_id other = f.scene->add_layer();
        f.scene->the_ui().close(f.scene->view);
        f.scene->inline_ui = [&](ui_frame& ui) {
            const nkx::context_ref ctx = ui;
            nkx_window(ctx, "Cell", nkx::rect{0, 0, 24, 20}, nkx::window_flags::no_scrollbar) {
                nkx_row(ctx, 4.0f, 1, 6.0f) {
                    const auto w = nkx::custom_widget(ctx);
                    painter_state clipped = get_painter_state();
                    clipped.clip = rect{0, 0, 1, 1};
                    WITH_STATE(clipped) {
                        ui.draw_in(w, [&](const rect& r) {
                            draw_rect_fill(r, BLUE);
                            CHECK_THROWS_WITH(push_layer(other), doctest::Contains("inside draw_in"));
                            CHECK_THROWS_WITH(clear(), doctest::Contains("inside draw_in"));
                            CHECK_THROWS_WITH((void) needs_redraw(other), doctest::Contains("inside draw_in"));
                        });
                    }
                }
            }
            WITH_LAYER(other) {}               // open again once the function returned
        };
        f.frame();
        // The whole cell, pixels 8..19 × 8..15: the scene's clip {0, 0, 1, 1} did not apply.
        CHECK(f.at(8, 8) == BLUE);
        CHECK(f.at(19, 15) == BLUE);
    }

    TEST_CASE("screenshot() in a view's build fails, naming the build") {
        fixture f;
        bool tried = false;
        f.scene->view.extra = [&](ui_frame&) {
            tried = true;
            CHECK_THROWS_WITH((void) screenshot(), doctest::Contains("inside a UI's build"));
        };
        f.frame();
        CHECK(tried);
    }

    TEST_CASE("declare_ui() in a view's build fails: UIs are declared in the constructor") {
        fixture f;
        bool tried = false;
        f.scene->view.extra = [&](ui_frame&) {
            tried = true;
            CHECK_THROWS_WITH((void) f.scene->add_ui({}), doctest::Contains("declare UIs in the scene's constructor"));
        };
        f.frame();
        CHECK(tried);
    }

    TEST_CASE("a view's build that throws ends the application (R57): the exception leaves the frame, then the "
              "scene exits in order") {
        // (as a text field's throw does, from its row, when the clipboard runs out of memory: lib_nuklearpp throws
        // it after Nuklear's call)
        fixture f;
        bool exited = false;
        f.scene->exited = [&exited] { exited = true; };
        f.scene->view.extra = [](ui_frame& ui) {
            nkx_row(nkx::context_ref(ui), 2, 1) {
                throw std::bad_alloc();
            }
        };
        CHECK_THROWS_AS(f.frame(), std::bad_alloc);
        // The application ending: finish() gives the scene on_exit, and its UI goes with it
        f.mgr.finish();
        CHECK(exited);
    }

    TEST_CASE("a scene's layers shown as images are forgotten with it; their image ids are not used again") {
        fixture f;
        const layer_id map = f.scene->add_layer({.size = dim{4, 4}, .redraw = redraw_mode::on_demand});
        int id = 0;
        f.scene->view.extra = [&](ui_frame&) { id = to_nk_image(map).handle.id; };
        f.frame();
        auto* images = detail::application_scoped <detail::ui_images>::maybe();
        REQUIRE(images != nullptr);
        REQUIRE(images->find(id) != nullptr);
        f.mgr.finish();                        // the scene goes, and its UIs
        CHECK(images->find(id) == nullptr);
        CHECK(images->id_of(map) != id);
    }

    TEST_CASE("an every-frame layer not pushed this frame shows nothing as an image") {
        fixture f;
        const layer_id hud = f.scene->add_layer();
        f.scene->style(hud).opacity = 0.0f;    // shown only through the UI
        bool push = true;
        f.scene->draw = [&] {
            if (push) {
                WITH_LAYER(hud) {
                    draw_rect_fill(rect{0, 0, 64, 48}, GREEN);
                }
            }
        };
        f.scene->view.extra = [hud](ui_frame& ui) {
            nkx::canvas(nkx::context_ref(ui)).image(nkx::rect{14, 6, 4, 4}, hud);
        };
        f.frame();
        CHECK(f.at(28, 12) == GREEN);
        push = false;
        f.frame();
        CHECK(f.at(28, 12) == WINDOW);
    }

    TEST_CASE("a nine-slice with an empty middle draws its borders only") {
        fixture f;
        const atlas frame_atlas = solid_picture(dim{4, 4}, colors::white);
        const atlas_address frame = frame_atlas.address(0);
        const nk_nine_slice slice = nine_slice(frame, insets{2, 2, 2, 2});
        f.scene->view.extra = [slice](ui_frame& ui) {
            nkx::canvas(nkx::context_ref(ui)).nine_slice(nkx::rect{12, 4, 8, 8}, slice, nk_rgb(0, 255, 0));
        };
        f.frame();
        // {12, 4, 8, 8} at scale 2: pixels 24..39 × 8..23; the 2-unit borders are green, the
        // middle 4×4 units (pixels 28..35 × 12..19) shows the window under it.
        CHECK(f.at(24, 8) == GREEN);
        CHECK(f.at(39, 23) == GREEN);
        CHECK(f.at(31, 15) == WINDOW);
    }

    TEST_CASE("a layer of the scene is an image, drawn as the layer is when the frame is drawn") {
        fixture f;
        const layer_id map = f.scene->add_layer({.size = dim{4, 4}, .redraw = redraw_mode::on_demand});
        f.scene->style(map).opacity = 0.0f;    // shown only through the UI
        f.scene->draw = [map] {
            WITH_LAYER(map) {
                draw_rect_fill(rect{0, 0, 4, 4}, GREEN);
            }
        };
        CHECK_THROWS_WITH((void) to_nk_image(map), doctest::Contains("to_nk_image(layer_id) outside the build of a UI"));
        f.scene->view.extra = [map](ui_frame& ui) {
            nkx::canvas(nkx::context_ref(ui)).image(nkx::rect{14, 6, 4, 4}, map);
        };
        f.frame();
        f.frame();                             // the layer drawn in the first frame
        // {14, 6, 4, 4} at scale 2: pixels 28..35 × 12..19.
        CHECK(f.at(28, 12) == GREEN);
        CHECK(f.at(35, 19) == GREEN);
        CHECK(f.at(36, 12) == WINDOW);
    }

    // A font is a UI font while it stays, as its font_id is; one about to go is refused.
    static_assert(nkx::font_like <font>);
    static_assert(!std::is_convertible_v <font, nkx::font_ref>);
    static_assert(!std::is_constructible_v <nkx::font_ref, const font&&>);
    static_assert(std::is_convertible_v <const font&, ui_font>);
    static_assert(!std::is_constructible_v <ui_font, font>);
    static_assert(!std::is_constructible_v <ui_font, const font&&>);
    static_assert(std::is_convertible_v <const font&, std::optional <ui_font>>);

    TEST_CASE("a font is a UI font where a font_id is: the UI's default, a ui_font's, lib_nuklearpp's") {
        fixture f;
        const font cga = font::create(bios_font::cga_8x8);
        const font vga = font::create(bios_font::vga_8x16);

        const nkx::font_ref small = cga;
        CHECK(small->height == doctest::Approx(8.0f));
        CHECK(nkx::font_ref(static_cast <font_id>(cga)) == small);  // the same font: the same Nuklear font
        const nkx::font_ref tall = vga;
        CHECK(tall->height == doctest::Approx(16.0f));
        const nkx::font_ref twice = ui_font{cga, {.scale = 2.0f}};
        CHECK(twice->height == doctest::Approx(16.0f));

        auto owned = std::make_unique <ui_scene>(ui_config{.scale = 2.0f, .font = cga});
        ui_scene& top = *owned;
        f.mgr.push_scene_sync(std::move(owned));
        std::optional <float> height;
        top.inline_ui = [&](ui_frame& ui) {
            height = nkx::font_height(nkx::context_ref(ui));
        };
        f.frame();
        REQUIRE(height.has_value());
        CHECK(*height == doctest::Approx(8.0f));
        f.mgr.finish();                        // the UIs go before their fonts
    }

    TEST_CASE("the UI's default font is the VGA BIOS font, nearest-filtered") {
        test::test_application app("ui default font");
        const font_id vga = neutrino::detail::require_ui_fonts().default_font();
        CHECK(get_font_properties(vga).line_height == 16);
        const auto& page = require_texture_registry().get(require_fonts_manager().get(vga).atlas, 0).first;
        const auto mode = page.native().get_scale_mode();
        REQUIRE(mode.has_value());
        CHECK(*mode == sdlpp::scale_mode::nearest);
    }

    TEST_CASE("an atlas picture is an image, tinted; it and the fonts survive a device reset") {
        fixture f;
        const atlas coin_atlas = solid_picture(dim{2, 2}, colors::white);
        const atlas_address coin = coin_atlas.address(0);
        f.scene->view.extra = [coin](ui_frame& ui) {
            const nkx::canvas c{nkx::context_ref(ui)};
            c.image(nkx::rect{14, 6, 4, 4}, coin, nk_rgb(0, 255, 0));
            c.text(nkx::rect{4, 11, 16, 8}, nk_rgb(255, 255, 255), "Hi");
        };
        f.frame();
        // {14, 6, 4, 4} at scale 2, the white picture tinted green: pixels 28..35 × 12..19.
        CHECK(f.at(28, 12) == GREEN);
        CHECK(f.at(35, 19) == GREEN);
        CHECK(f.at(36, 12) == WINDOW);
        const image before = f.out.to_image();

        // The frame is drawn again after the reset, so the targets need nothing back.
        f.out.on_lost([](texture&) {});
        texture again = make_output(dim{64, 48});
        again.on_lost([](texture&) {});
        SDL_Event reset{};
        reset.type = SDL_EVENT_RENDER_DEVICE_RESET;
        f.app.feed(reset);
        {
            const renderer_target_scope into{again.bind()};
            again.fill(colors::black);
            f.mgr.render();
        }
        CHECK(same_pixels(before, again.to_image()));
    }

    TEST_CASE("a click on a UI window goes to the UI; a click beside it to the scene") {
        fixture f;
        f.frame();                             // a UI takes events once it has been drawn
        f.feed(motion(10, 10));
        f.feed(button(10, 10, true));
        f.feed(button(10, 10, false));
        CHECK(f.scene->events.empty());

        f.feed(motion(60, 44));
        f.feed(button(60, 44, true));
        f.feed(button(60, 44, false));
        CHECK(f.scene_got(sdlpp::event_type::mouse_motion));
        CHECK(f.scene_got(sdlpp::event_type::mouse_button_down));
        CHECK(f.scene_got(sdlpp::event_type::mouse_button_up));
    }

    TEST_CASE("a release goes where its press went") {
        fixture f;
        f.frame();
        SUBCASE("pressed beside the window, released over it: the scene's") {
            f.feed(button(60, 44, true));
            f.feed(motion(10, 10));            // a drag of the scene's goes on over the UI
            f.feed(button(10, 10, false));
            CHECK(f.scene_got(sdlpp::event_type::mouse_motion));
            CHECK(f.scene_got(sdlpp::event_type::mouse_button_up));
        }
        SUBCASE("pressed on the window, released beside it: the UI's") {
            f.feed(button(10, 10, true));
            f.feed(motion(60, 44));
            f.feed(button(60, 44, false));
            CHECK_FALSE(f.scene_got(sdlpp::event_type::mouse_button_up));
            CHECK_FALSE(f.scene_got(sdlpp::event_type::mouse_motion));
        }
    }

    TEST_CASE("the scene's snapshot loses what the UI took") {
        fixture f;
        f.frame();
        SUBCASE("a press on the window: the button, and the pointer over it") {
            f.feed(motion(10, 10));
            f.feed(button(10, 10, true));
            const input_snapshot got = f.updated(left_pressed_at(10, 10));
            CHECK_FALSE(got.held(mouse_button::left));
            CHECK_FALSE(got.pressed(mouse_button::left));
            CHECK_FALSE(got.pointer().on_screen);
        }
        SUBCASE("a press beside it: all of it") {
            f.feed(motion(60, 44));
            f.feed(button(60, 44, true));
            const input_snapshot got = f.updated(left_pressed_at(60, 44));
            CHECK(got.pressed(mouse_button::left));
            CHECK(got.pointer().on_screen);
        }
    }

    TEST_CASE("a press the UI never saw, dragged across it, stays the scene's") {
        fixture f;
        f.feed(button(60, 44, true));          // before the first frame: the UI takes nothing
        f.frame();
        f.scene->events.clear();
        f.feed(motion(10, 10, SDL_BUTTON_LMASK));
        CHECK(f.scene_got(sdlpp::event_type::mouse_motion));
        input_snapshot in = left_pressed_at(10, 10);
        in.set_mouse(mouse_button::left, button_state{.held = true});
        const input_snapshot got = f.updated(in);
        CHECK(got.held(mouse_button::left));
        CHECK(got.pointer().on_screen);
        f.feed(button(10, 10, false));
        CHECK(f.scene_got(sdlpp::event_type::mouse_button_up));
    }

    TEST_CASE("a UI shown over a drag of another scene's UI does not take it") {
        fixture f;
        std::optional <nkx::point> mouse;
        f.scene->view.extra = [&](ui_frame& ui) { mouse = nkx::input(nkx::context_ref(ui)).mouse_position(); };
        f.frame();
        f.feed(motion(10, 10));
        f.feed(button(10, 10, true));          // the bottom UI's press
        // A passes_input scene whose window, {0, 0, 24, 20} at scale 1, lies under the mouse.
        auto owned = std::make_unique <ui_scene>(ui_config{.scale = 1.0f}, scene_flags::passes_input);
        ui_scene& top = *owned;
        f.mgr.push_scene_sync(std::move(owned));
        f.frame();
        f.feed(motion(12, 14, SDL_BUTTON_LMASK));
        f.frame();
        REQUIRE(mouse.has_value());
        CHECK(mouse->x == doctest::Approx(6.0f)); // the drag goes on in the bottom UI's units
        CHECK(mouse->y == doctest::Approx(7.0f));

        // The top UI's own press holds the mouse; the bottom UI, still holding its press, keeps
        // where its mouse was.
        top.events.clear();
        f.feed(button(12, 14, true, SDL_BUTTON_RIGHT));
        f.feed(motion(16, 16, SDL_BUTTON_LMASK | SDL_BUTTON_RMASK));
        CHECK(top.events.empty());             // the top UI took both
        f.frame();
        CHECK(mouse->x == doctest::Approx(6.0f));
        CHECK(mouse->y == doctest::Approx(7.0f));
        f.feed(button(16, 16, false, SDL_BUTTON_RIGHT));
        f.feed(button(16, 16, false));
    }

    TEST_CASE("windows closed or opened under a still mouse: the wheel and the pointer follow") {
        fixture f;
        f.frame();
        f.feed(motion(10, 10));
        f.scene->events.clear();
        f.scene->the_ui().close(f.scene->view);
        f.frame();                             // the window is gone from under the mouse
        f.feed(wheel(10, 10));
        CHECK(f.scene_got(sdlpp::event_type::mouse_wheel));
        input_snapshot in = left_pressed_at(10, 10);
        in.set_mouse(mouse_button::left, {});
        CHECK(f.updated(in).pointer().on_screen);

        f.scene->events.clear();
        f.scene->the_ui().show(f.scene->view);
        f.frame();                             // the window is back under the mouse
        f.feed(wheel(10, 10));
        CHECK_FALSE(f.scene_got(sdlpp::event_type::mouse_wheel));
        CHECK_FALSE(f.updated(in).pointer().on_screen);
    }

    TEST_CASE("a UI takes the wheel where the wheel turns, and not while a press that is not its own is held") {
        fixture f;
        f.frame();
        // No motion yet: the mouse is over none of the UI's windows (Nuklear's starts at (0, 0),
        // on the window).
        input_snapshot still = left_pressed_at(60, 44);
        still.set_mouse(mouse_button::left, {});
        CHECK(f.updated(still).pointer().on_screen);
        f.feed(wheel(60, 44));
        CHECK(f.scene_got(sdlpp::event_type::mouse_wheel));
        // The wheel's own position, not the last motion's.
        f.feed(motion(10, 10));
        f.scene->events.clear();
        f.feed(wheel(60, 44));
        CHECK(f.scene_got(sdlpp::event_type::mouse_wheel));
        f.scene->events.clear();
        f.feed(wheel(10, 10));
        CHECK_FALSE(f.scene_got(sdlpp::event_type::mouse_wheel));
        // A press the UI never saw, dragged across its window: the wheel is the scene's.
        f.feed(motion(12, 12, SDL_BUTTON_LMASK));
        f.scene->events.clear();
        f.feed(wheel(12, 12));
        CHECK(f.scene_got(sdlpp::event_type::mouse_wheel));
    }

    TEST_CASE("a UI uncovered after presses and releases it never saw judges the wheel by SDL's buttons") {
        fixture f;
        f.frame();
        const auto covered = [&f](const std::function <void()>& meanwhile) {
            auto cover = std::make_unique <ui_scene>(ui_config{.scale = 1.0f});
            cover->the_ui().close(cover->view);
            f.mgr.push_scene_sync(std::move(cover));
            f.frame();
            meanwhile();
            scenes_manager::pop_scene();
            deliver(f.mgr);
            f.frame();
        };
        // A press beside the window, released under a cover: none is held when the wheel turns
        // over the window, before any motion.
        f.feed(button(60, 44, true));
        covered([&f] { f.feed(button(60, 44, false)); });
        f.scene->events.clear();
        f.feed(wheel(10, 10));
        CHECK_FALSE(f.scene_got(sdlpp::event_type::mouse_wheel));
        // A press made under a cover is held across the window: the wheel is the scene's.
        covered([&f] { f.feed(button(10, 10, true)); });
        f.scene->events.clear();
        f.feed(wheel(10, 10));
        CHECK(f.scene_got(sdlpp::event_type::mouse_wheel));
        f.feed(button(10, 10, false));
    }

    TEST_CASE("the mouse is mapped through the UI layer's style and the UI scale") {
        fixture f;
        f.scene->style(f.scene->the_ui().layer()).offset = render_delta{16, 0};
        f.frame();
        // The window {0, 0, 24, 20} at scale 2, moved 16 right: render x 16..63.
        CHECK(f.at(10, 10) == BLACK);
        CHECK(f.at(16, 10) == WINDOW);
        f.feed(button(10, 10, true));          // left of it: the scene's
        f.feed(button(10, 10, false));
        CHECK(f.scene_got(sdlpp::event_type::mouse_button_down));
        f.scene->events.clear();
        f.feed(motion(20, 10));
        f.feed(button(20, 10, true));          // on it
        f.feed(button(20, 10, false));
        CHECK(f.scene->events.empty());
    }

    TEST_CASE("a UI not drawn in the last frame takes nothing") {
        fixture f;
        f.feed(button(10, 10, true));          // before the first frame
        CHECK(f.scene_got(sdlpp::event_type::mouse_button_down));
    }

    TEST_CASE("a text field with the keyboard takes the keys, starts text input and keeps its keys from the global actions") {
        fixture f;
        std::string text;
        f.scene->view.extra = [&](ui_frame& ui) {
            const nkx::context_ref ctx = ui;
            nkx_row(ctx, 8.0f, 1) {
                (void) nkx::edit(ctx, text);
            }
        };
        f.frame();
        // A click on the field, {4, 4, 16, 8} units: it gets the keyboard.
        f.feed(motion(16, 12));
        f.feed(button(16, 12, true));
        f.frame();
        f.feed(button(16, 12, false));
        f.frame();
        REQUIRE(f.scene->the_ui().typing());
        CHECK(SDL_TextInputActive(get_window().get()));

        f.scene->events.clear();
        f.feed(key_event(SDL_SCANCODE_M, SDLK_M, true));
        f.feed(text_event("m"));
        f.feed(key_event(SDL_SCANCODE_M, SDLK_M, false));
        CHECK(f.scene->events.empty());
        f.frame();
        CHECK(text == "m");
        // An input method's composition and its candidates are the field's too.
        f.feed(composition_event(SDL_EVENT_TEXT_EDITING));
        f.feed(composition_event(SDL_EVENT_TEXT_EDITING_CANDIDATES));
        CHECK(f.scene->events.empty());

        int map_toggles = 0;
        int screenshots = 0;
        int menus = 0;
        int saves = 0;
        const global_action map{{key::m}, [&] { ++map_toggles; }};
        const global_action shot{{key::f5}, [&] { ++screenshots; }};
        const global_action menu{{key::escape}, [&] { ++menus; }};
        const global_action save{{mods::ctrl + key::s}, [&] { ++saves; }};
        input_snapshot in;
        in.set_key(key::m, button_state{.pressed = true, .held = true});
        in.set_key(key::f5, button_state{.pressed = true, .held = true});
        in.set_key(key::escape, button_state{.pressed = true, .held = true});
        (void) f.mgr.fire_global_actions(in);
        CHECK(map_toggles == 0);               // "m" types into the field
        CHECK(menus == 0);                     // Escape edits it
        CHECK(screenshots == 1);               // F5 is no key of the field's

        input_snapshot ctrl;
        ctrl.set_modifiers(modifier::lctrl);
        ctrl.set_key(key::lctrl, button_state{.held = true});
        ctrl.set_key(key::s, button_state{.pressed = true, .held = true});
        (void) f.mgr.fire_global_actions(ctrl);
        CHECK(saves == 1);                     // Ctrl+S is no shortcut of the field's

        // Every key the field edits with is its own: Ctrl+E (line end), Ctrl+C with the
        // clipboard, Insert, and the keypad's, the rarer keypad keys too.
        int fired = 0;
        const global_action line_end{{mods::ctrl + key::e}, [&] { ++fired; }};
        const global_action copy{{mods::ctrl + key::c}, [&] { ++fired; }};
        const global_action insert{{key::insert}, [&] { ++fired; }};
        const std::array keypad{key::kp_5, static_cast <key>(SDL_SCANCODE_KP_EQUALS),
                                static_cast <key>(SDL_SCANCODE_KP_COMMA), static_cast <key>(SDL_SCANCODE_KP_00)};
        std::vector <global_action> keypad_actions;
        for (const key k : keypad) {
            keypad_actions.emplace_back(global_action{{k}, [&] { ++fired; }});
        }
        input_snapshot edits;
        edits.set_modifiers(modifier::lctrl);
        edits.set_key(key::lctrl, button_state{.held = true});
        edits.set_key(key::e, button_state{.pressed = true, .held = true});
        edits.set_key(key::c, button_state{.pressed = true, .held = true});
        (void) f.mgr.fire_global_actions(edits);
        input_snapshot ins;
        ins.set_key(key::insert, button_state{.pressed = true, .held = true});
        (void) f.mgr.fire_global_actions(ins);
        for (const key k : keypad) {
            input_snapshot pad;
            pad.set_key(k, button_state{.pressed = true, .held = true});
            (void) f.mgr.fire_global_actions(pad);
        }
        CHECK(fired == 0);

        // The scenes get the live input without the edges of what fired, the field's keys
        // left in: its UI, not the global actions, keeps them from its scene.
        const auto passed = f.mgr.fire_global_actions(in);
        REQUIRE(passed.has_value());
        CHECK(passed->pressed(key::m));
        CHECK_FALSE(passed->pressed(key::f5));

        // A press beside the window takes the keyboard from the field (Nuklear reads the press
        // while it is held), and text input stops.
        f.feed(button(60, 44, true));
        f.frame();
        f.feed(button(60, 44, false));
        f.frame();
        CHECK_FALSE(f.scene->the_ui().typing());
        CHECK_FALSE(SDL_TextInputActive(get_window().get()));
        (void) f.mgr.fire_global_actions(in);
        CHECK(map_toggles == 1);
        CHECK(menus == 1);
        CHECK(screenshots == 3);
    }

    TEST_CASE("in a frame without a fixed step, what the UI takes stays the UI's, and the rest reaches the scene at the next step") {
        fixture f;
        std::string text;
        f.scene->view.extra = [&](ui_frame& ui) {
            const nkx::context_ref ctx = ui;
            nkx_row(ctx, 8.0f, 1) {
                (void) nkx::edit(ctx, text);
            }
        };
        f.frame();
        SUBCASE("a key typed into a field with the keyboard") {
            f.feed(motion(16, 12));
            f.feed(button(16, 12, true));
            f.frame();
            f.feed(button(16, 12, false));
            f.frame();
            REQUIRE(f.scene->the_ui().typing());
            // M tapped within the frame: the UI took the press and the release.
            f.feed(key_event(SDL_SCANCODE_M, SDLK_M, true));
            f.feed(text_event("m"));
            f.feed(key_event(SDL_SCANCODE_M, SDLK_M, false));
            input_snapshot tapped;
            tapped.set_key(key::m, button_state{.pressed = true, .released = true});
            f.mgr.keep_edges(tapped);
            f.frame();                         // the UI forgets what it took that frame
            const input_snapshot got = f.updated(input_snapshot{});
            CHECK_FALSE(got.pressed(key::m));
            CHECK_FALSE(got.released(key::m));
            CHECK(text == "m");
        }
        SUBCASE("a click beside the window") {
            f.feed(motion(60, 44));
            f.feed(button(60, 44, true));
            f.mgr.keep_edges(left_pressed_at(60, 44));
            f.frame();
            input_snapshot holding = left_pressed_at(60, 44);
            holding.set_mouse(mouse_button::left, button_state{.held = true});
            const input_snapshot got = f.updated(holding);
            CHECK(got.pressed(mouse_button::left));
            CHECK(got.held(mouse_button::left));
        }
    }

    TEST_CASE("a toolkit field without the clipboard leaves Ctrl+C, X and V to the global actions") {
        fixture f;
        std::string text;
        bool focus = true;
        f.scene->view.extra = [&](ui_frame& ui) {
            nkx::ui::context& toolkit = ui;
            nkx_row(nkx::context_ref(ui), 8.0f, 1) {
                if (focus) {
                    nkx::ui::set_focus(toolkit, "name");
                    focus = false;
                }
                (void) nkx::ui::edit(toolkit, "name", text, {.flags = nkx::edit_field & ~nkx::edit_flags::clipboard});
            }
        };
        f.frame();
        f.frame();
        REQUIRE(f.scene->the_ui().typing());
        int copies = 0;
        int selects = 0;
        const global_action copy{{mods::ctrl + key::c}, [&] { ++copies; }};
        const global_action select_all{{mods::ctrl + key::a}, [&] { ++selects; }};
        input_snapshot in;
        in.set_modifiers(modifier::lctrl);
        in.set_key(key::lctrl, button_state{.held = true});
        in.set_key(key::c, button_state{.pressed = true, .held = true});
        in.set_key(key::a, button_state{.pressed = true, .held = true});
        (void) f.mgr.fire_global_actions(in);
        CHECK(copies == 1);                    // no clipboard: Ctrl+C is no key of the field's
        CHECK(selects == 0);                   // Ctrl+A selects all in it
    }

    TEST_CASE("WITH_UI adds windows inline in render(), to the frame the views were built into") {
        fixture f;
        f.scene->inline_ui = [](ui_frame& ui) {
            const nkx::context_ref ctx = ui;
            nkx_window(ctx, "Inline", nkx::rect{26, 0, 4, 4}, nkx::window_flags::no_scrollbar) {
            }
        };
        f.frame();
        CHECK(f.at(52, 2) == WINDOW);
        CHECK(f.at(50, 2) == BLACK);
    }

    TEST_CASE("a scene held by a transition: its UI gets no events until the transition ends") {
        // Drawn into the window: a change with a transition takes its old picture from it.
        test::test_application app{"ui held"};
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <test::idle_scene>());
        int clicks = 0;
        auto owned = std::make_unique <ui_scene>();
        ui_scene& held = *owned;
        held.view.extra = [&clicks](ui_frame& ui) {
            const nkx::context_ref ctx = ui;
            nkx_row(ctx, 8.0f, 1, 16.0f) {     // pixels 8 .. 39 × 8 .. 23
                if (nkx::button(ctx, "B").clicked) {
                    ++clicks;
                }
            }
        };
        // Ends at its first update.
        struct one_step {
            int left = 1;
            void update(sim_duration) { --left; }
            void draw(const transition_frame&) const {}
            [[nodiscard]] bool finished() const { return left <= 0; }
        };
        neutrino::push_scene(std::move(owned), one_step{});
        deliver(mgr);
        const auto click = [&mgr] {
            mgr.render();                      // shown
            mgr.handle_event(motion(20, 14));
            mgr.handle_event(button(20, 14, true));
            mgr.render();
            mgr.handle_event(button(20, 14, false));
            mgr.render();
            mgr.render();
        };
        click();
        CHECK(clicks == 0);
        CHECK(held.events.empty());
        mgr.fixed_update(sim_duration{1.0f / 60.0f}, {}); // the transition ends
        click();
        CHECK(clicks == 1);
        mgr.finish();
    }

    TEST_CASE("a scene covered by a full-screen one: its UI is not drawn and lets go") {
        fixture f;
        f.frame();
        f.feed(button(10, 10, true));          // the UI's press
        auto cover = std::make_unique <ui_scene>(ui_config{.scale = 1.0f});
        ui_scene& top = *cover;
        top.the_ui().close(top.view);          // nothing of its UI under the mouse
        f.mgr.push_scene_sync(std::move(cover));
        f.frame();
        const int builds = f.scene->view.builds;
        f.frame();
        CHECK(f.scene->view.builds == builds); // hidden: not built
        f.feed(button(10, 10, false));         // the release goes to the scene on top
        CHECK(std::ranges::find(top.events, sdlpp::event_type::mouse_button_up) != top.events.end());
        CHECK_FALSE(f.scene_got(sdlpp::event_type::mouse_button_up));
    }
}
