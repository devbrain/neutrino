// Drive the real SIMPLEX_MAIN callbacks from doctest's existing main.
#define SDL_MAIN_HANDLED
#include <neutrino/simplex/entry_point.hh>
#undef main

#include <doctest/doctest.h>
#include <neutrino/video/device.hh>
#include <neutrino/video/painter/layer_ops.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/texture/screenshot.hh>
#include <neutrino/video/texture/texture.hh>
#include <neutrino/input/action.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <sdlpp/app/game_application.hh>
#include <functional>
#include <limits>
#include <vector>
#include <stdexcept>
#include <string>
#include <utility>

#include "simplex/detail/application_access.hh"

namespace {
    struct probe_state {
        int width = 64;
        int height = 48;
        float scale = 1.0f;
        bool create_result = true;
        bool update_result = true;
        int cleanup_failure = 0;
        std::function<void()> create;
        std::function<void()> update;
        std::vector<float> updates;
        std::vector<neutrino::input_snapshot> inputs;
        int constructor_failure = 0;
        bool constructor_settings = false;
        int created = 0;
        int cleaned = 0;
        int destroyed = 0;
        std::vector<std::string> arguments_before_startup{"unset"};
        std::vector<std::string> arguments;
        bool video_alive_at_cleanup = false;
        bool video_alive_at_destruction = false;
        bool window_alive_at_destruction = false;
        SDL_Window* window = nullptr;
        // on_close_requested: its answer, how often it was asked, and 1 to throw.
        bool close_result = true;
        int close_asked = 0;
        int close_failure = 0;
        // The canvas size before startup and in on_create; whether builtin_font() refused before
        // startup and served in on_destroy.
        neutrino::dim canvas_before_startup{-1, -1};
        neutrino::dim canvas_in_create{-1, -1};
        bool font_refused_before_startup = false;
        bool font_in_cleanup = false;
        neutrino::simplex::application* self = nullptr;
    };
    probe_state probe;

    class probe_app final : public neutrino::simplex::application {
        public:
            probe_app() {
                probe.self = this;
                probe.arguments_before_startup = arguments();
                probe.canvas_before_startup = canvas_size();
                try {
                    static_cast <void>(builtin_font());
                } catch (const std::runtime_error&) {
                    probe.font_refused_before_startup = true;
                }
                if (probe.constructor_settings) {
                    // SIMPLEX_MAIN applies its own after the constructor.
                    set_canvas_size(10, 10);
                    set_title("set by the constructor");
                    set_scale(2.0f);
                }
                if (probe.constructor_failure == 1) throw std::runtime_error("constructor failure");
                if (probe.constructor_failure == 2) throw 42;
            }

            ~probe_app() override {
                ++probe.destroyed;
                probe.video_alive_at_destruction = SDL_WasInit(SDL_INIT_VIDEO) != 0;
                if (probe.window) {
                    probe.window_alive_at_destruction = SDL_GetWindowID(probe.window) != 0;
                }
            }

            bool on_create() override {
                ++probe.created;
                probe.arguments = arguments();
                probe.window = SDL_GetRenderWindow(neutrino::get_renderer().get()); // the window is internal
                probe.canvas_in_create = canvas_size();
                if (probe.create) probe.create();
                return probe.create_result;
            }

            bool on_update(float dt, const neutrino::input_snapshot& input) override {
                probe.updates.push_back(dt);
                probe.inputs.push_back(input);
                if (probe.update) probe.update();
                return probe.update_result;
            }

            bool on_close_requested() override {
                ++probe.close_asked;
                if (probe.close_failure == 1) throw std::runtime_error("close failure");
                return probe.close_result;
            }

            void on_destroy() override {
                probe.font_in_cleanup = builtin_font().valid();
                ++probe.cleaned;
                probe.video_alive_at_cleanup = SDL_WasInit(SDL_INIT_VIDEO) != 0;
                if (probe.cleanup_failure == 1) throw std::runtime_error("cleanup failure");
                if (probe.cleanup_failure == 2) throw 42;
            }
    };
}

SIMPLEX_MAIN(probe_app, probe.width, probe.height, "Simplex entry test", probe.scale)

namespace {
    // Access the virtual frame hooks through member pointers, without inventing
    // a derived object or changing the production clock. This runs the real engine
    // frame with an exact delta, including an empty one.
    struct frame_driver : sdlpp::game_application {
        static void frame(sdlpp::game_application& app, float dt) {
            const auto update = &frame_driver::on_update;
            const auto draw = &frame_driver::on_render;
            (app.*update)(dt);
            (app.*draw)(neutrino::get_renderer());
        }
    };

    class app_session {
        public:
            app_session() {
                probe = {};
                SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
                SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
                SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
            }

            ~app_session() {
                quit();
                SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
                SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
                SDL_ResetHint(SDL_HINT_RENDER_DRIVER);
            }

            SDL_AppResult init() {
                char name[] = "simplex-test";
                char level[] = "--level=3";
                char* argv[] = {name, level, nullptr};
                return SDL_AppInit(&state, 2, argv);
            }

            void frame(float dt) {
                auto& owner = *static_cast<neutrino::simplex::application*>(state);
                auto* runtime = neutrino::simplex::detail::application_access::runtime(owner);
                frame_driver::frame(*static_cast<sdlpp::game_application*>(runtime), dt);
            }

            void quit() { SDL_AppQuit(std::exchange(state, nullptr), SDL_APP_SUCCESS); }
            void* state = nullptr;
    };

    // A target texture of the caller's, bound around a frame: the frame must leave it bound.
    class capture_target {
        public:
            capture_target() : renderer(neutrino::get_renderer().get()), previous(SDL_GetRenderTarget(renderer)) {
                texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, 64, 48);
                REQUIRE(texture != nullptr);
                REQUIRE(SDL_SetRenderTarget(renderer, texture));
            }
            ~capture_target() {
                SDL_SetRenderTarget(renderer, previous);
                SDL_DestroyTexture(texture);
            }
            SDL_Renderer* renderer;
            SDL_Texture* previous;
            SDL_Texture* texture;
    };

    // on_update runs once per frame, with the frame's elapsed seconds.
    constexpr float frame_dt = 1.0f / 60.0f;

    // Scene changes arrive as SDL events: hand the queued ones to the application.
    void deliver_queued_events(void* state) {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            REQUIRE(SDL_AppEvent(state, &event) == SDL_APP_CONTINUE);
        }
    }

    struct other_scene final : neutrino::base_scene {
        int* updates;
        explicit other_scene(int* counter) : updates(counter) {}
        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot&) override { ++*updates; }
        void render() override {}
    };

    // What the window shows at (x, y): the canvas is the window's size, at a scale of 1.
    void check_pixel(int x, int y, Uint8 red, Uint8 green, Uint8 blue) {
        const neutrino::image shot = neutrino::screenshot();
        const auto pixel = shot.get_pixel(x, y);
        REQUIRE(pixel.has_value());
        CHECK(pixel->r == red);
        CHECK(pixel->g == green);
        CHECK(pixel->b == blue);
    }
}

TEST_SUITE("neutrino::simplex entry point") {
    TEST_CASE("forwards arguments and events and destroys the owner before SDL") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        REQUIRE(session.state != nullptr);
        CHECK(probe.arguments_before_startup.empty());
        CHECK(probe.arguments == std::vector<std::string>{"--level=3"});
        CHECK(probe.created == 1);
        CHECK(SDL_AppIterate(session.state) == SDL_APP_CONTINUE);
        SDL_Event event{};
        event.type = SDL_EVENT_QUIT;
        CHECK(SDL_AppEvent(session.state, &event) == SDL_APP_SUCCESS);
        CHECK(SDL_AppIterate(session.state) == SDL_APP_SUCCESS);
        session.quit();
        CHECK(probe.cleaned == 1);
        CHECK(probe.destroyed == 1);
        CHECK(probe.video_alive_at_cleanup);
        CHECK(probe.video_alive_at_destruction);
        CHECK(probe.window_alive_at_destruction);
        CHECK(SDL_WasInit(0) == 0);
    }

    TEST_CASE("constructor exceptions become initialization failure") {
        app_session session;
        SUBCASE("standard exception") { probe.constructor_failure = 1; }
        SUBCASE("unknown exception") { probe.constructor_failure = 2; }
        CHECK(session.init() == SDL_APP_FAILURE);
        CHECK(session.state == nullptr);
        CHECK(probe.created == 0);
        CHECK(probe.cleaned == 0);
        CHECK(probe.destroyed == 0);
        CHECK(SDL_WasInit(0) == 0);
        session.quit(); // SDL still calls AppQuit after a failed AppInit.
    }

    TEST_CASE("SDL initialization failure still destroys the constructed owner") {
        app_session session;
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "simplex-invalid-driver", SDL_HINT_OVERRIDE);
        CHECK(session.init() == SDL_APP_FAILURE);
        REQUIRE(session.state != nullptr);
        session.quit();
        CHECK(probe.created == 0);
        CHECK(probe.cleaned == 0);
        CHECK(probe.destroyed == 1);
        CHECK(SDL_WasInit(0) == 0);
    }

    TEST_CASE("renderer initialization failure releases the window and owner") {
        app_session session;
        SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "simplex-invalid-renderer", SDL_HINT_OVERRIDE);
        CHECK(session.init() == SDL_APP_FAILURE);
        REQUIRE(session.state != nullptr);
        session.quit();
        CHECK(probe.created == 0);
        CHECK(probe.cleaned == 0);
        CHECK(probe.destroyed == 1);
        CHECK(probe.video_alive_at_destruction);
        CHECK(SDL_WasInit(0) == 0);
    }

    TEST_CASE("SIMPLEX_MAIN's settings win over the constructor's") {
        app_session session;
        probe.constructor_settings = true;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        SDL_Window* const window = SDL_GetRenderWindow(neutrino::get_renderer().get());
        int width = 0, height = 0;
        REQUIRE(SDL_GetWindowSize(window, &width, &height));
        CHECK(width == probe.width);
        CHECK(height == probe.height);
        CHECK(std::string(SDL_GetWindowTitle(window)) == "Simplex entry test");
    }

    TEST_CASE("the setters are for before startup") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& owner = *static_cast<neutrino::simplex::application*>(session.state);
        CHECK_THROWS(owner.set_canvas_size(10, 10));
        CHECK_THROWS(owner.set_title("late"));
        CHECK_THROWS(owner.set_scale(2.0f));
        CHECK_THROWS(owner.set_fullscreen(true));
        CHECK_THROWS(owner.set_vsync(false));
        SDL_Window* const window = SDL_GetRenderWindow(neutrino::get_renderer().get());
        int width = 0, height = 0;
        REQUIRE(SDL_GetWindowSize(window, &width, &height));
        CHECK(width == probe.width);
        CHECK(height == probe.height);
        CHECK(std::string(SDL_GetWindowTitle(window)) == "Simplex entry test");
    }

    TEST_CASE("a program that set no canvas size does not start") {
        app_session session;
        char name[] = "simplex-test";
        char* argv[] = {name, nullptr};
        int sentinel = 0;
        void* state = &sentinel;
        CHECK(neutrino::simplex::detail::start(&state, 1, argv, std::make_unique<probe_app>()) == SDL_APP_FAILURE);
        CHECK(state == nullptr);
        CHECK(probe.created == 0);
        CHECK(probe.destroyed == 1);
        CHECK(SDL_WasInit(0) == 0);
    }

    TEST_CASE("SIMPLEX_MAIN without a scale keeps the constructor's") {
        app_session session;
        auto app = std::make_unique<probe_app>();
        app->set_scale(2.0f);
        neutrino::simplex::detail::main_settings(64, 48, "No scale").apply(*app);
        char name[] = "simplex-test";
        char* argv[] = {name, nullptr};
        void* state = nullptr;
        REQUIRE(neutrino::simplex::detail::start(&state, 1, argv, std::move(app)) == SDL_APP_CONTINUE);
        int width = 0, height = 0;
        REQUIRE(SDL_GetWindowSize(SDL_GetRenderWindow(neutrino::get_renderer().get()), &width, &height));
        CHECK(width == 128);
        CHECK(height == 96);
        neutrino::simplex::detail::quit(state);
        CHECK(probe.cleaned == 1);
        CHECK(probe.destroyed == 1);
    }

    TEST_CASE("set_fullscreen and set_vsync reach the window and the renderer") {
        app_session session;
        bool fullscreen = false;
        bool vsync = true;
        SUBCASE("the defaults: windowed, in step with the display") {}
        SUBCASE("fullscreen, not in step") {
            fullscreen = true;
            vsync = false;
        }
        auto app = std::make_unique<probe_app>();
        if (fullscreen) app->set_fullscreen(true);
        if (!vsync) app->set_vsync(false);
        neutrino::simplex::detail::main_settings(64, 48, "Window settings").apply(*app);
        char name[] = "simplex-test";
        char* argv[] = {name, nullptr};
        void* state = nullptr;
        REQUIRE(neutrino::simplex::detail::start(&state, 1, argv, std::move(app)) == SDL_APP_CONTINUE);
        SDL_Window* const window = SDL_GetRenderWindow(neutrino::get_renderer().get());
        CHECK(((SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0) == fullscreen);
        int presented = -2;
        REQUIRE(SDL_GetRenderVSync(neutrino::get_renderer().get(), &presented));
        CHECK(presented == (vsync ? 1 : 0));
        neutrino::simplex::detail::quit(state);
    }

    TEST_CASE("canvas_size is the size set, {0, 0} before; builtin_font serves from on_create to on_destroy") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        CHECK(probe.canvas_before_startup == neutrino::dim{0, 0});
        CHECK(probe.canvas_in_create == neutrino::dim{probe.width, probe.height});
        CHECK(probe.self->canvas_size() == neutrino::dim{probe.width, probe.height});
        CHECK(probe.font_refused_before_startup);
        // White text with the built-in font: an 8 x 8 letter at the canvas's top-left.
        probe.update = [] {
            neutrino::clear(neutrino::colors::black);
            neutrino::draw_text(neutrino::point{0, 0}, "A", probe.self->builtin_font());
        };
        session.frame(frame_dt);
        const neutrino::image shot = neutrino::screenshot();
        int lit = 0;
        for (int y = 0; y < 10; ++y) {
            for (int x = 0; x < 10; ++x) {
                const auto pixel = shot.get_pixel(x, y);
                REQUIRE(pixel.has_value());
                if (pixel->r == 255 && pixel->g == 255 && pixel->b == 255) {
                    ++lit;
                    CHECK(x < 8);
                    CHECK(y < 8);
                }
            }
        }
        CHECK(lit > 8);
        CHECK(lit < 64);
        session.quit();
        CHECK(probe.font_in_cleanup);
    }

    TEST_CASE("callbacks safely reject an absent application") {
        CHECK(SDL_AppIterate(nullptr) == SDL_APP_FAILURE);
        SDL_Event event{};
        CHECK(SDL_AppEvent(nullptr, &event) == SDL_APP_FAILURE);
        SDL_AppQuit(nullptr, SDL_APP_FAILURE);
    }
}


TEST_SUITE("neutrino::simplex frames") {
    TEST_CASE("update runs once per frame with the frame's elapsed time, not clamped") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        // Whatever the frame's length: an empty frame, short ones, and a stall longer than the
        // engine's fixed-step clamp (application_config::fixed.max_frame, 0.25 s).
        const std::vector<float> frames{0.01f, 0.0f, 0.02f, 0.5f, 3.0f};
        for (float dt : frames) {
            session.frame(dt);
        }
        CHECK(probe.updates == frames);
    }

    TEST_CASE("a real iteration passes the time measured since the previous frame") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        SDL_Delay(30);
        REQUIRE(SDL_AppIterate(session.state) == SDL_APP_CONTINUE);
        REQUIRE(probe.updates.size() == 1);
        CHECK(probe.updates[0] >= 0.03f);
    }

    TEST_CASE("a popped simplex scene gets no more updates and the program ends") {
        app_session session;
        probe.update = [] { neutrino::pop_scene(); };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        REQUIRE(SDL_AppIterate(session.state) == SDL_APP_CONTINUE);
        REQUIRE(probe.updates.size() == 1);
        deliver_queued_events(session.state);
        CHECK(SDL_AppIterate(session.state) == SDL_APP_SUCCESS);
        CHECK(probe.updates.size() == 1);
    }

    TEST_CASE("a replaced simplex scene gets no more updates; its replacement runs") {
        app_session session;
        int other_updates = 0;
        probe.update = [&other_updates] {
            neutrino::replace_scene(std::make_unique<other_scene>(&other_updates));
        };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        REQUIRE(SDL_AppIterate(session.state) == SDL_APP_CONTINUE);
        REQUIRE(probe.updates.size() == 1);
        deliver_queued_events(session.state);
        for (int frame = 0; frame < 3; ++frame) {
            session.frame(frame_dt * 2.0f);
        }
        CHECK(probe.updates.size() == 1);
        CHECK(other_updates > 0);
    }

    TEST_CASE("global actions fire before on_update and take their press from its snapshot") {
        app_session session;
        std::vector<std::size_t> fired_after;
        const neutrino::global_action fullscreen{{neutrino::key::f11}, [&fired_after] {
            fired_after.push_back(probe.updates.size());
        }};
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        SDL_Event key{};
        key.type = SDL_EVENT_KEY_DOWN;
        key.key.scancode = SDL_SCANCODE_F11;
        key.key.down = true;
        REQUIRE(SDL_AppEvent(session.state, &key) == SDL_APP_CONTINUE);
        session.frame(frame_dt);
        REQUIRE(probe.inputs.size() == 1);
        CHECK(fired_after == std::vector<std::size_t>{0});
        CHECK_FALSE(probe.inputs[0].key(neutrino::key::f11).pressed);
    }

    TEST_CASE("updates receive keyboard mouse wheel and gamepad snapshots, edges in their frame only") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        SDL_VirtualJoystickDesc desc{};
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.nbuttons = 1;
        desc.button_mask = 1u << SDL_GAMEPAD_BUTTON_SOUTH;
        desc.name = "Simplex input snapshot test";
        struct virtual_gamepad {
            SDL_JoystickID id;
            ~virtual_gamepad() { if (id) SDL_DetachVirtualJoystick(id); }
        } pad{SDL_AttachVirtualJoystick(&desc)};
        REQUIRE(pad.id != 0);
        SDL_Event added{};
        added.type = SDL_EVENT_GAMEPAD_ADDED;
        added.gdevice.which = pad.id;
        REQUIRE(SDL_AppEvent(session.state, &added) == SDL_APP_CONTINUE);

        SDL_Event key{};
        key.type = SDL_EVENT_KEY_DOWN;
        key.key.scancode = SDL_SCANCODE_SPACE;
        key.key.down = true;
        REQUIRE(SDL_AppEvent(session.state, &key) == SDL_APP_CONTINUE);
        SDL_Event mouse{};
        mouse.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        mouse.button.button = SDL_BUTTON_LEFT;
        mouse.button.down = true;
        REQUIRE(SDL_AppEvent(session.state, &mouse) == SDL_APP_CONTINUE);
        SDL_Event wheel{};
        wheel.type = SDL_EVENT_MOUSE_WHEEL;
        wheel.wheel.y = 2.0f;
        REQUIRE(SDL_AppEvent(session.state, &wheel) == SDL_APP_CONTINUE);
        SDL_Event button{};
        button.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        button.gbutton.which = pad.id;
        button.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
        button.gbutton.down = true;
        REQUIRE(SDL_AppEvent(session.state, &button) == SDL_APP_CONTINUE);

        // Each frame runs exactly one update, which sees the edges of that frame's events.
        const auto next_frame = [&]() -> neutrino::input_snapshot {
            const auto before = probe.inputs.size();
            REQUIRE(SDL_AppIterate(session.state) == SDL_APP_CONTINUE);
            REQUIRE(probe.inputs.size() == before + 1);
            return probe.inputs.back();
        };
        const auto check_buttons = [](const neutrino::input_snapshot& input,
                                      bool pressed, bool released, bool held) {
            CHECK(input.gamepad_connected(0));
            for (const auto state : {input.key(sdlpp::scancode::space),
                                     input.mouse(sdlpp::mouse_button::left),
                                     input.gamepad_button_state(0, sdlpp::gamepad_button::south)}) {
                CHECK(state.pressed == pressed);
                CHECK(state.released == released);
                CHECK(state.held == held);
            }
        };
        const auto first = next_frame();
        check_buttons(first, true, false, true);
        CHECK(first.wheel() == 2);
        const auto second = next_frame();
        check_buttons(second, false, false, true);
        CHECK(second.wheel() == 0);
        // Copies remain stable even after the engine clears its transient state.
        check_buttons(first, true, false, true);

        key.type = SDL_EVENT_KEY_UP;
        key.key.down = false;
        mouse.type = SDL_EVENT_MOUSE_BUTTON_UP;
        mouse.button.down = false;
        button.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
        button.gbutton.down = false;
        REQUIRE(SDL_AppEvent(session.state, &key) == SDL_APP_CONTINUE);
        REQUIRE(SDL_AppEvent(session.state, &mouse) == SDL_APP_CONTINUE);
        REQUIRE(SDL_AppEvent(session.state, &button) == SDL_APP_CONTINUE);
        check_buttons(next_frame(), false, true, false);
        check_buttons(next_frame(), false, false, false);
    }

    TEST_CASE("pointer snapshots use scaled window coordinates while drawing to the canvas") {
        app_session session;
        probe.scale = 3.0f;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto* renderer = neutrino::get_renderer().get();
        // Verify the window's scale and viewport offset: first with the dummy driver's mouse
        // where it starts, at (0,0), which is outside the viewport and stays unclamped, then
        // with it moved inside the window.
        const SDL_Rect viewport{7, 5, probe.width - 7, probe.height - 5};
        REQUIRE(SDL_SetRenderViewport(renderer, &viewport));
        float x = 0.0f, y = 0.0f;
        SDL_GetMouseState(&x, &y);
        probe.update = [&] {
            REQUIRE(SDL_GetRenderTarget(renderer) != nullptr);
            const auto& pointer = probe.inputs.back().pointer();
            CHECK(pointer.window.x == doctest::Approx(x));
            CHECK(pointer.window.y == doctest::Approx(y));
            CHECK(pointer.render.x == doctest::Approx(x / probe.scale - static_cast<float>(viewport.x)));
            CHECK(pointer.render.y == doctest::Approx(y / probe.scale - static_cast<float>(viewport.y)));
            CHECK(pointer.on_screen == (SDL_GetMouseFocus() != nullptr));
        };
        session.frame(frame_dt);
        CHECK(probe.updates.size() == 1);
        CHECK(SDL_GetRenderTarget(renderer) == nullptr);

        // The dummy driver has no warp of its own: SDL moves its mouse to the point directly.
        x = 60.0f;
        y = 45.0f;
        SDL_WarpMouseInWindow(SDL_GetRenderWindow(renderer), x, y);
        REQUIRE(SDL_SetRenderViewport(renderer, &viewport));
        session.frame(frame_dt);   // render (60 / 3 - 7, 45 / 3 - 5) = (13, 10)
        CHECK(probe.updates.size() == 2);
    }

    TEST_CASE("callback drawing survives the engine clear and canvas pixels persist") {
        app_session session;
        probe.create = [] {
            neutrino::draw_point(1, 1, sdlpp::colors::green);
            neutrino::set_draw_color(sdlpp::colors::red);
        };
        probe.update = [] {
            if (probe.updates.size() == 1) neutrino::draw_point(3, 3);
            if (probe.updates.size() == 2) neutrino::draw_point(4, 4);
        };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        {
            capture_target output;
            session.frame(frame_dt);
            CHECK(SDL_GetRenderTarget(output.renderer) == output.texture);
        }
        check_pixel(1, 1, 0, 255, 0);
        check_pixel(3, 3, 255, 0, 0);
        check_pixel(4, 4, 0, 0, 0);
        session.frame(frame_dt); // the next frame draws on what the last one left
        check_pixel(1, 1, 0, 255, 0);
        check_pixel(3, 3, 255, 0, 0);
        check_pixel(4, 4, 255, 0, 0);
        probe.update = [] {
            // The renderer's colour is scratch: each draw call sets its own, and so does a raw clear.
            REQUIRE(neutrino::get_renderer().set_draw_color(sdlpp::colors::blue));
            REQUIRE(neutrino::get_renderer().clear());
        };
        session.frame(frame_dt);
        check_pixel(1, 1, 0, 0, 255);
        check_pixel(3, 3, 0, 0, 255);
    }

    TEST_CASE("clear(c) and clear() in on_update clear the canvas, as olcPixelGameEngine's Clear") {
        app_session session;
        probe.create = [] { neutrino::draw_point(1, 1, sdlpp::colors::green); };
        probe.update = [] {
            if (probe.updates.size() == 1) neutrino::clear(sdlpp::colors::blue);
            if (probe.updates.size() == 2) neutrino::clear(); // to transparent: the window shows black
        };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        session.frame(frame_dt);
        check_pixel(1, 1, 0, 0, 255);
        check_pixel(5, 5, 0, 0, 255);
        session.frame(frame_dt);
        check_pixel(1, 1, 0, 0, 0);
        check_pixel(5, 5, 0, 0, 0);
    }

    TEST_CASE("in on_update, a texture the program bound is cleared, not the canvas") {
        app_session session;
        neutrino::color cleared{1, 2, 3, 4};
        neutrino::color coloured{};
        probe.create = [] { neutrino::draw_point(1, 1, sdlpp::colors::green); };
        probe.update = [&] {
            auto side = neutrino::texture::create(neutrino::dim{2, 2}, neutrino::texture_access::target);
            REQUIRE(side.has_value());
            side->fill(sdlpp::colors::red);
            WITH_TARGET(*side) {
                neutrino::clear();
            }
            cleared = *side->to_image().get_pixel(0, 0);
            WITH_TARGET(*side) {
                neutrino::clear(sdlpp::colors::blue);
            }
            coloured = *side->to_image().get_pixel(1, 1);
        };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        session.frame(frame_dt);
        CHECK(cleared.a == 0);                 // to transparent
        CHECK(coloured == neutrino::color{0, 0, 255, 255});
        check_pixel(1, 1, 0, 255, 0);          // the canvas is left alone
    }

    TEST_CASE("a render reset clears the canvas to black; a lost device ends the program") {
        // Simplex records nothing to redraw its canvas from: a reset leaves it cleared.
        for (const SDL_EventType reset : {SDL_EVENT_RENDER_TARGETS_RESET, SDL_EVENT_RENDER_DEVICE_RESET}) {
            CAPTURE(static_cast <int>(reset));
            app_session session;
            probe.create = [] { neutrino::draw_point(1, 1, sdlpp::colors::green); };
            REQUIRE(session.init() == SDL_APP_CONTINUE);
            session.frame(frame_dt);
            check_pixel(1, 1, 0, 255, 0);
            SDL_Event event{};
            event.type = reset;
            REQUIRE(SDL_AppEvent(session.state, &event) == SDL_APP_CONTINUE);
            session.frame(frame_dt); // the update draws nothing: the canvas as the reset left it
            check_pixel(1, 1, 0, 0, 0);
        }

        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        SDL_Event lost{};
        lost.type = SDL_EVENT_RENDER_DEVICE_LOST;
        CHECK(SDL_AppEvent(session.state, &lost) == SDL_APP_FAILURE);
    }

    TEST_CASE("the painter state set in on_create lasts into on_update, between frames") {
        // on_create runs as the simplex scene, so what it sets is the scene's.
        app_session session;
        const neutrino::color color{12, 34, 56, 78};
        probe.create = [color] {
            neutrino::set_draw_color(color);
            neutrino::set_draw_blend_mode(neutrino::blend_mode::blend);
        };
        probe.update = [color] {
            CHECK(neutrino::get_draw_color() == color);
            CHECK(neutrino::get_draw_blend_mode() == neutrino::blend_mode::blend);
        };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        session.frame(frame_dt);
        session.frame(frame_dt);
        CHECK(probe.updates.size() == 2);
    }

    TEST_CASE("what on_update sets lasts into the next frame's on_update") {
        app_session session;
        const neutrino::color color{90, 80, 70, 60};
        probe.update = [color] {
            if (probe.updates.size() == 1) {
                neutrino::set_draw_color(color);
            } else {
                CHECK(neutrino::get_draw_color() == color);
            }
        };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        session.frame(frame_dt);
        session.frame(frame_dt);
        CHECK(probe.updates.size() == 2);
    }

    TEST_CASE("a push left by on_create fails startup") {
        app_session session;
        probe.create = [] { neutrino::push_state(); };
        CHECK(session.init() == SDL_APP_FAILURE);
        CHECK(probe.updates.empty());
    }

    TEST_CASE("a push left by on_update fails the program") {
        app_session session;
        probe.update = [] { neutrino::push_state(); };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        CHECK(SDL_AppIterate(session.state) == SDL_APP_FAILURE);
        CHECK(SDL_AppIterate(session.state) == SDL_APP_SUCCESS);
        CHECK(probe.updates.size() == 1);
    }

    TEST_CASE("returning false stops the program and never invokes another update") {
        app_session session;
        probe.update_result = false;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        session.frame(frame_dt);
        REQUIRE(probe.updates.size() == 1);
        CHECK(SDL_AppIterate(session.state) == SDL_APP_SUCCESS);
        session.frame(frame_dt);
        CHECK(probe.updates.size() == 1);
        session.quit();
        CHECK(probe.cleaned == 1);
        CHECK(probe.destroyed == 1);
    }

    TEST_CASE("update exceptions restore the target and stop future callbacks") {
        app_session session;
        probe.update = [] { throw std::runtime_error("update failure"); };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        {
            capture_target output;
            CHECK(SDL_AppIterate(session.state) == SDL_APP_FAILURE);
            CHECK(SDL_GetRenderTarget(output.renderer) == output.texture);
            CHECK(SDL_AppIterate(session.state) == SDL_APP_SUCCESS);
            CHECK(probe.updates.size() == 1);
        }
        session.quit();
        CHECK(probe.cleaned == 1);
    }

    TEST_CASE("failed creation has no frame callbacks and receives cleanup once") {
        app_session session;
        SUBCASE("false") { probe.create_result = false; }
        SUBCASE("exception") { probe.create = [] { throw std::runtime_error("create failure"); }; }
        SUBCASE("unknown exception") { probe.create = [] { throw 42; }; }
        CHECK(session.init() == SDL_APP_FAILURE);
        REQUIRE(session.state != nullptr);
        CHECK(SDL_GetRenderTarget(neutrino::get_renderer().get()) == nullptr);
        CHECK(SDL_AppIterate(session.state) == SDL_APP_SUCCESS);
        CHECK(probe.updates.empty());
        session.quit();
        CHECK(probe.created == 1);
        CHECK(probe.cleaned == 1);
        CHECK(probe.destroyed == 1);
    }

    TEST_CASE("throwing cleanup during shutdown stops callbacks and is not repeated") {
        app_session session;
        SUBCASE("standard exception") { probe.cleanup_failure = 1; }
        SUBCASE("unknown exception") { probe.cleanup_failure = 2; }
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& owner = *static_cast<neutrino::simplex::application*>(session.state);
        auto* runtime = neutrino::simplex::detail::application_access::runtime(owner);
        runtime->on_quit();
        CHECK(probe.cleaned == 1);
        CHECK(probe.video_alive_at_cleanup);
        CHECK(SDL_AppIterate(session.state) == SDL_APP_SUCCESS);
        CHECK(probe.updates.empty());
        runtime->on_quit();
        CHECK(probe.cleaned == 1);
        session.quit();
        CHECK(probe.cleaned == 1);
        CHECK(probe.destroyed == 1);
    }
}

TEST_SUITE("neutrino::simplex close requests") {
    TEST_CASE("a quit request asks on_close_requested: false goes on running, true quits") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        SDL_Event event{};
        event.type = SDL_EVENT_QUIT;
        probe.close_result = false;
        CHECK(SDL_AppEvent(session.state, &event) == SDL_APP_CONTINUE);
        CHECK(probe.close_asked == 1);
        session.frame(frame_dt);
        CHECK(probe.updates.size() == 1);
        probe.close_result = true;
        CHECK(SDL_AppEvent(session.state, &event) == SDL_APP_SUCCESS);
        CHECK(probe.close_asked == 2);
        session.frame(frame_dt);
        CHECK(probe.updates.size() == 1);
        session.quit();
        CHECK(probe.cleaned == 1);
    }

    TEST_CASE("a program that stopped itself is not asked") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        probe.update_result = false;
        session.frame(frame_dt);
        SDL_Event event{};
        event.type = SDL_EVENT_QUIT;
        CHECK(SDL_AppEvent(session.state, &event) == SDL_APP_SUCCESS);
        CHECK(probe.close_asked == 0);
    }

    TEST_CASE("an exception from on_close_requested fails the program, reported with the event") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        probe.close_failure = 1;
        SDL_Event event{};
        event.type = SDL_EVENT_QUIT;
        CHECK(SDL_AppEvent(session.state, &event) == SDL_APP_FAILURE);
        CHECK(probe.close_asked == 1);
        session.frame(frame_dt);
        CHECK(probe.updates.empty());
        session.quit();
        CHECK(probe.cleaned == 1);
    }
}

TEST_SUITE("neutrino::simplex scaling") {
    TEST_CASE("scale enlarges the window and leaves callback coordinates at the canvas size") {
        app_session session;
        probe.width = 320;
        probe.height = 200;
        probe.scale = 3.0f;
        auto check_coordinates = [] {
            const auto logical = neutrino::render_size();
            CHECK(logical.width == 320);
            CHECK(logical.height == 200);
            const auto point = neutrino::to_render_coords(sdlpp::point<float>{30.0f, 30.0f});
            CHECK(point.x == doctest::Approx(10.0f));
            CHECK(point.y == doctest::Approx(10.0f));
        };
        probe.create = check_coordinates;
        probe.update = check_coordinates;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        int width = 0, height = 0;
        REQUIRE(SDL_GetWindowSize(SDL_GetRenderWindow(neutrino::get_renderer().get()), &width, &height));
        CHECK(width == 960);
        CHECK(height == 600);
        session.frame(frame_dt);
    }

    TEST_CASE("the setters refuse sizes and scales that are not positive") {
        app_session session;
        probe_app app;
        CHECK_THROWS_AS(app.set_canvas_size(0, 48), std::invalid_argument);
        CHECK_THROWS_AS(app.set_canvas_size(64, -1), std::invalid_argument);
        CHECK_THROWS_AS(app.set_scale(0.0f), std::invalid_argument);
        CHECK_THROWS_AS(app.set_scale(-1.0f), std::invalid_argument);
        CHECK_THROWS_AS(app.set_scale(std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);
        CHECK_THROWS_AS(app.set_scale(std::numeric_limits<float>::infinity()), std::invalid_argument);
        CHECK_NOTHROW(app.set_canvas_size(64, 48));
        CHECK_NOTHROW(app.set_scale(0.5f));
    }

    TEST_CASE("invalid sizes and scales fail before SDL startup or float to int conversion") {
        app_session session;
        SUBCASE("zero width") { probe.width = 0; }
        SUBCASE("negative height") { probe.height = -1; }
        SUBCASE("zero scale") { probe.scale = 0.0f; }
        SUBCASE("negative scale") { probe.scale = -1.0f; }
        SUBCASE("NaN") { probe.scale = std::numeric_limits<float>::quiet_NaN(); }
        SUBCASE("infinity") { probe.scale = std::numeric_limits<float>::infinity(); }
        SUBCASE("large finite scale") { probe.scale = std::numeric_limits<float>::max(); }
        SUBCASE("window width overflows") { probe.width = std::numeric_limits<int>::max(); probe.scale = 2.0f; }
        SUBCASE("window height overflows") { probe.height = std::numeric_limits<int>::max(); probe.scale = 2.0f; }
        SUBCASE("scaled dimension truncates to zero") { probe.scale = std::numeric_limits<float>::min(); }
        CHECK(session.init() == SDL_APP_FAILURE);
        CHECK(session.state == nullptr);
        CHECK(probe.created == 0);
        CHECK(probe.cleaned == 0);
        CHECK(SDL_WasInit(0) == 0);
    }

    TEST_CASE("INT_MAX is representable at unit scale without float rounding") {
        app_session session;
        // Launching validates the settings without allocating the enormous canvas.
        probe_app app;
        app.set_canvas_size(std::numeric_limits<int>::max(), 48);
        CHECK_NOTHROW(neutrino::simplex::detail::application_access::launch(app));
        CHECK(probe.created == 0);
        CHECK(SDL_WasInit(0) == 0);
    }
}
