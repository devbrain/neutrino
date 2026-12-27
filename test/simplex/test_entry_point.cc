// Drive the real SIMPLEX_MAIN callbacks from doctest's existing main.
#define SDL_MAIN_HANDLED
#include <neutrino/simplex/entry_point.hh>
#undef main

#include <doctest/doctest.h>
#include <neutrino/video/device.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/painter/draw_curves.hh>
#include <neutrino/video/painter/layer_ops.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/texture/screenshot.hh>
#include <neutrino/input/action.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <sdlpp/app/game_application.hh>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <optional>
#include <vector>
#include <stdexcept>
#include <string>
#include <utility>

#include "simplex/detail/application_access.hh"
#include "simplex/detail/application_adapter.hh"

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
        std::function<void()> close;
        std::function<void()> cleanup;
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
        // The canvas size before startup and in on_create; whether the drawing refused before
        // startup and served in on_destroy.
        neutrino::dim canvas_before_startup{-1, -1};
        neutrino::dim canvas_in_create{-1, -1};
        bool drawing_refused_before_startup = false;
        bool drawing_in_cleanup = false;
        // The screen the constructor asks for: true colour, and a palette.
        bool true_color = false;
        std::optional <neutrino::palette> palette;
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
                    draw_point(0, 0, 1);
                } catch (const std::runtime_error&) {
                    probe.drawing_refused_before_startup = true;
                }
                if (probe.true_color) set_true_color();
                if (probe.palette) set_palette(*probe.palette);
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
                if (probe.close) probe.close();
                if (probe.close_failure == 1) throw std::runtime_error("close failure");
                return probe.close_result;
            }

            void on_destroy() override {
                draw_point(0, 0, 7);
                probe.drawing_in_cleanup = get_pixel(0, 0) == neutrino::vga_palette().get_color(7);
                ++probe.cleaned;
                probe.video_alive_at_cleanup = SDL_WasInit(SDL_INIT_VIDEO) != 0;
                if (probe.cleanup) probe.cleanup();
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

    void check_pixel(int x, int y, const neutrino::color& c) {
        check_pixel(x, y, c.r, c.g, c.b);
    }

    // Entry @p index of the VGA palette.
    neutrino::color vga(int index) {
        return neutrino::vga_palette().get_color(static_cast <std::size_t>(index));
    }

    neutrino::simplex::application& owner_of(const app_session& session) {
        return *static_cast<neutrino::simplex::application*>(session.state);
    }

    // How many times the screen was uploaded to its texture.
    std::uint64_t uploads(const app_session& session) {
        auto& adapter = neutrino::simplex::detail::application_access::adapter(owner_of(session));
        return adapter.screen()->upload_count();
    }

    // The palette entries of the screen's pixels in the @p w x @p h area at (@p x, @p y), row by row.
    std::vector <std::uint8_t> entries(int x, int y, int w, int h) {
        std::vector <std::uint8_t> out;
        for (int row = y; row < y + h; ++row) {
            for (int column = x; column < x + w; ++column) {
                out.push_back(probe.self->get_index(column, row));
            }
        }
        return out;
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
        CHECK_THROWS(owner.set_palette(neutrino::ega_palette()));
        CHECK_THROWS(owner.set_true_color());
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

    TEST_CASE("canvas_size is the size set, {0, 0} before; the drawing serves from on_create to on_destroy") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        CHECK(probe.canvas_before_startup == neutrino::dim{0, 0});
        CHECK(probe.canvas_in_create == neutrino::dim{probe.width, probe.height});
        CHECK(probe.self->canvas_size() == neutrino::dim{probe.width, probe.height});
        CHECK(probe.drawing_refused_before_startup);
        // White text with the built-in font: an 8 x 8 letter at the screen's top-left.
        probe.update = [] {
            probe.self->clear();
            probe.self->draw_text(0, 0, "A", 15);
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
        CHECK(probe.drawing_in_cleanup);
    }

    TEST_CASE("the drawing is refused once on_destroy has returned") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& owner = owner_of(session);
        neutrino::simplex::detail::application_access::runtime(owner)->on_quit();
        CHECK(probe.cleaned == 1);
        CHECK_THROWS_AS(owner.clear(), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(owner.get_pixel(0, 0)), std::runtime_error);
        CHECK_THROWS_AS(owner.set_palette_color(1, sdlpp::colors::red), std::runtime_error);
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

    TEST_CASE("pointer snapshots use scaled window coordinates") {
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

    TEST_CASE("the screen's pixels persist between frames, and a frame leaves the caller's target bound") {
        app_session session;
        probe.create = [] { probe.self->draw_point(1, 1, 2); };
        probe.update = [] {
            if (probe.updates.size() == 1) probe.self->draw_point(3, 3, 4);
            if (probe.updates.size() == 2) probe.self->draw_point(4, 4, 4);
        };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        {
            capture_target output;
            session.frame(frame_dt);
            CHECK(SDL_GetRenderTarget(output.renderer) == output.texture);
        }
        check_pixel(1, 1, vga(2));
        check_pixel(3, 3, vga(4));
        check_pixel(4, 4, vga(0));
        session.frame(frame_dt); // the next frame draws on what the last one left
        check_pixel(1, 1, vga(2));
        check_pixel(3, 3, vga(4));
        check_pixel(4, 4, vga(4));
    }

    TEST_CASE("clear(c) fills the screen, and clear() with entry 0, as olcPixelGameEngine's Clear") {
        app_session session;
        probe.create = [] { probe.self->draw_point(1, 1, 2); };
        probe.update = [] {
            if (probe.updates.size() == 1) probe.self->clear(1);
            if (probe.updates.size() == 2) probe.self->clear();
        };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        session.frame(frame_dt);
        check_pixel(1, 1, vga(1));
        check_pixel(5, 5, vga(1));
        session.frame(frame_dt);
        check_pixel(1, 1, vga(0));
        check_pixel(5, 5, vga(0));
    }

    TEST_CASE("the engine's drawing is refused in the callbacks: the program draws on its screen") {
        const auto refused = [](const std::function <void()>& call) {
            CHECK_THROWS_WITH_AS(call(), doctest::Contains("draws on its screen"), std::runtime_error);
        };
        app_session session;
        bool asked = false;
        probe.update = [&] {
            asked = true;
            refused([] { neutrino::draw_point(1, 1, sdlpp::colors::green); });
            refused([] { neutrino::clear(sdlpp::colors::blue); });
            refused([] { neutrino::set_draw_color(sdlpp::colors::red); });
            refused([] { static_cast <void>(neutrino::get_draw_color()); });
            refused([] { neutrino::push_state(); });
        };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        session.frame(frame_dt);
        CHECK(asked);
        check_pixel(1, 1, vga(0));             // nothing reached the window
    }

    TEST_CASE("an engine drawing call fails each callback with the refusal, as a throw does") {
        // What the call threw, kept by the callback, which then lets it through.
        static std::string thrown;
        thrown.clear();
        const auto draw_and_keep = [] {
            try {
                neutrino::draw_point(0, 0);
            } catch (const std::runtime_error& error) {
                thrown = error.what();
                throw;
            }
        };
        app_session session;
        SUBCASE("on_create fails startup") {
            probe.create = draw_and_keep;
            CHECK(session.init() == SDL_APP_FAILURE);
            CHECK(probe.updates.empty());
        }
        SUBCASE("on_update fails the program") {
            probe.update = draw_and_keep;
            REQUIRE(session.init() == SDL_APP_CONTINUE);
            CHECK(SDL_AppIterate(session.state) == SDL_APP_FAILURE);
            CHECK(SDL_AppIterate(session.state) == SDL_APP_SUCCESS);
            CHECK(probe.updates.size() == 1);
        }
        SUBCASE("on_close_requested fails the program") {
            probe.close = draw_and_keep;
            REQUIRE(session.init() == SDL_APP_CONTINUE);
            SDL_Event event{};
            event.type = SDL_EVENT_QUIT;
            CHECK(SDL_AppEvent(session.state, &event) == SDL_APP_FAILURE);
            CHECK(probe.close_asked == 1);
        }
        SUBCASE("on_destroy: logged and contained there") {
            probe.cleanup = draw_and_keep;
            REQUIRE(session.init() == SDL_APP_CONTINUE);
            session.quit();
            CHECK(probe.cleaned == 1);
            CHECK(probe.destroyed == 1);
        }
        CHECK(thrown.find("draws on its screen") != std::string::npos);
    }

    TEST_CASE("outside the callbacks a painter call fails as it does anywhere with no scene current") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        session.frame(frame_dt);
        try {
            neutrino::draw_point(0, 0);
            FAIL("a painter call with no scene current drew");
        } catch (const std::runtime_error& error) {
            const std::string message = error.what();
            CHECK(message.find("no scene current") != std::string::npos);
            CHECK(message.find("draws on its screen") == std::string::npos);
        }
    }

    TEST_CASE("a render reset keeps the screen's pixels; a lost device ends the program") {
        for (const bool true_color : {false, true}) {
            for (const SDL_EventType reset : {SDL_EVENT_RENDER_TARGETS_RESET, SDL_EVENT_RENDER_DEVICE_RESET}) {
                CAPTURE(true_color);
                CAPTURE(static_cast <int>(reset));
                app_session session;
                probe.true_color = true_color;
                probe.create = [] { probe.self->draw_point(1, 1, 2); };
                REQUIRE(session.init() == SDL_APP_CONTINUE);
                session.frame(frame_dt);
                check_pixel(1, 1, vga(2));
                const std::uint64_t before = uploads(session);
                SDL_Event event{};
                event.type = reset;
                REQUIRE(SDL_AppEvent(session.state, &event) == SDL_APP_CONTINUE);
                session.frame(frame_dt); // the update draws nothing: the screen as it was
                check_pixel(1, 1, vga(2));
                // A device reset loses the texture: the pixels go up again. Targets keep it.
                CHECK(uploads(session) == before + (reset == SDL_EVENT_RENDER_DEVICE_RESET ? 1 : 0));
            }
        }

        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        SDL_Event lost{};
        lost.type = SDL_EVENT_RENDER_DEVICE_LOST;
        CHECK(SDL_AppEvent(session.state, &lost) == SDL_APP_FAILURE);
    }

    TEST_CASE("the pixel modes set in on_create last into on_update, between frames") {
        app_session session;
        probe.true_color = true;
        probe.create = [] { probe.self->set_blend_mode(neutrino::blend_mode::add); };
        probe.update = [] { probe.self->draw_point(1, 1, neutrino::color{60, 0, 0, 255}); };
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        session.frame(frame_dt);
        check_pixel(1, 1, 60, 0, 0);
        session.frame(frame_dt);
        check_pixel(1, 1, 120, 0, 0);
        CHECK(probe.updates.size() == 2);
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

namespace {
    // A palette of @p colours.
    neutrino::palette palette_of(const std::vector <neutrino::color>& colours) {
        auto made = sdlpp::palette::create(static_cast <int>(colours.size()));
        REQUIRE(made.has_value());
        REQUIRE(made->set_colors(colours).has_value());
        return std::move(*made);
    }

    // Runs @p draw in one on_update of a started program, then shows the frame.
    void draw_frame(app_session& session, std::function <void()> draw) {
        probe.update = std::move(draw);
        session.frame(frame_dt);
        probe.update = {};
    }

    // Each channel of @p got is within 2 of @p want: what blending rounds to.
    void check_near(const neutrino::color& got, int r, int g, int b) {
        CHECK(std::abs(got.r - r) <= 2);
        CHECK(std::abs(got.g - g) <= 2);
        CHECK(std::abs(got.b - b) <= 2);
    }
}

namespace {
    // How many of the painter's set draw_painter_shape() draws.
    constexpr int painter_shapes = 22;

    // The painter's set, shape @p shape of it, on @p target in @p c: a simplex program and an
    // engine canvas take the same calls.
    template <typename Target, typename Colour>
    void draw_painter_shape(Target& target, int shape, const Colour& c) {
        using neutrino::point;
        using neutrino::render_pos;
        const std::vector <point> zigzag{{3, 40}, {12, 30}, {20, 44}, {30, 28}, {40, 42}};
        const std::vector <point> notch{{3, 40}, {12, 30}, {20, 36}, {30, 28}, {40, 42}};
        const std::vector <render_pos> fan{{4.5f, 4.5f}, {30.25f, 8.0f}, {22.0f, 30.5f}, {6.0f, 20.0f}};
        switch (shape) {
            case 0: target.draw_line(neutrino::line{2, 3, 50, 20}, c); break;
            case 1: target.draw_line_aa(2, 3, 50, 20, c); break;
            case 2: target.draw_line_aa(point{60, 2}, point{4, 44}, c); break;
            case 3: target.draw_line_aa(neutrino::line{10, 40, 30, 2}, c); break;
            case 4: target.draw_line_thick(2, 3, 50, 20, 5.0f, c); break;
            case 5: target.draw_line_thick(point{60, 2}, point{4, 44}, 3.5f, c); break;
            case 6: target.draw_line_thick(neutrino::line{10, 40, 30, 2}, 2.0f, c); break;
            case 7: target.draw_line_dashed(point{2, 3}, point{60, 40}, 5, 3, c); break;
            case 8: target.draw_line_dashed(neutrino::line{60, 2, 4, 44}, 4, 2, c); break;
            case 9: target.draw_line_dotted(point{2, 3}, point{60, 40}, 3, c); break;
            case 10: target.draw_line_dotted(neutrino::line{60, 2, 4, 44}, 4, c); break;
            case 11: target.draw_arrow(point{4, 40}, point{50, 8}, 10, 30.0f, c); break;
            case 12: target.draw_arrow(point{4, 40}, point{50, 8}, 10, 30.0f, 3.0f, c); break;
            case 13: target.draw_arrow(neutrino::line{60, 44, 10, 4}, 8, 25.0f, c); break;
            case 14: target.draw_arrow(neutrino::line{60, 44, 10, 4}, 8, 25.0f, 2.5f, c); break;
            case 15: target.draw_cross(point{30, 24}, 20, c); break;
            case 16: target.draw_cross(point{30, 24}, 20, 4.0f, c); break;
            case 17: target.draw_polyline(zigzag, c); break;
            case 18: target.draw_polyline(neutrino::cubic_bezier({2, 46}, {10, -20}, {50, 60}, {62, 2}), c,
                                          neutrino::closed::yes); break;
            case 19: target.fill_polygon(notch, c); break;
            case 20: target.fill_polygon(fan, c); break;
            case 21:
                target.fill_polygon(neutrino::ellipse({40.0f, 24.0f}, 18.0f, 11.0f), c);
                target.draw_circle(neutrino::circle{{16, 16}, 9}, c);
                target.draw_circle_fill(neutrino::circle{{16, 36}, 7}, c);
                break;
            default: FAIL("no painter shape ", shape);
        }
    }
}

TEST_SUITE("neutrino::simplex screen") {
    TEST_CASE("the default screen has 256 colours, the VGA palette's, and starts at entry 0") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        for (int i = 0; i < 256; ++i) {
            CHECK(app.get_palette_color(i) == vga(i));
        }
        CHECK(app.get_index(5, 5) == 0);
        draw_frame(session, [] {
            for (int i = 0; i < 16; ++i) probe.self->draw_point(i, 0, i);
        });
        for (int i = 0; i < 16; ++i) {
            CAPTURE(i);
            CHECK(app.get_index(i, 0) == i);
            CHECK(app.get_pixel(i, 0) == vga(i));
            check_pixel(i, 0, vga(i));
        }
    }

    TEST_CASE("on 256 colours a number is written as it is and a colour as the nearest entry") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        draw_frame(session, [] {
            probe.self->draw_point(0, 0, 200);
            probe.self->draw_point(1, 0, vga(4));
            probe.self->draw_point(2, 0, neutrino::color{171, 1, 1, 255});
            probe.self->draw_point(neutrino::point{3, 0}, 9);
        });
        CHECK(app.get_index(0, 0) == 200);
        CHECK(app.get_index(1, 0) == 4);
        CHECK(app.get_index(2, 0) == 4);
        CHECK(app.get_index(neutrino::point{3, 0}) == 9);
        CHECK(app.get_pixel(neutrino::point{3, 0}) == vga(9));
        check_pixel(0, 0, vga(200));
    }

    TEST_CASE("a number outside 0-255 is refused") {
        CHECK_THROWS_AS(neutrino::simplex::screen_color(256), std::invalid_argument);
        CHECK_THROWS_AS(neutrino::simplex::screen_color(-1), std::invalid_argument);
        CHECK(neutrino::simplex::screen_color(255).is_index());
        CHECK(neutrino::simplex::screen_color(0).index() == 0);
        CHECK_FALSE(neutrino::simplex::screen_color(sdlpp::colors::red).is_index());
    }

    TEST_CASE("outside the screen get_pixel is transparent black and get_index 0") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        draw_frame(session, [] { probe.self->clear(5); });
        for (const neutrino::point p : {neutrino::point{-1, 0}, neutrino::point{0, -1},
                                        neutrino::point{probe.width, 0}, neutrino::point{0, probe.height}}) {
            CAPTURE(p.x);
            CAPTURE(p.y);
            CHECK(app.get_pixel(p) == neutrino::color{0, 0, 0, 0});
            CHECK(app.get_index(p) == 0);
        }
        CHECK(app.get_index(probe.width - 1, probe.height - 1) == 5);
    }

    TEST_CASE("set_palette gives entries 0 up, and black past its end") {
        app_session session;
        probe.palette = palette_of({sdlpp::colors::red, sdlpp::colors::blue});
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        CHECK(app.get_palette_color(0) == sdlpp::colors::red);
        CHECK(app.get_palette_color(1) == sdlpp::colors::blue);
        CHECK(app.get_palette_color(2) == neutrino::color{0, 0, 0, 255});
        CHECK(app.get_palette_color(255) == neutrino::color{0, 0, 0, 255});
        draw_frame(session, [] { probe.self->draw_point(1, 1, 1); });
        check_pixel(0, 0, 255, 0, 0);          // the screen starts at entry 0
        check_pixel(1, 1, 0, 0, 255);
    }

    TEST_CASE("set_palette refuses an invalid palette and one of more than 256 colours") {
        app_session session;
        probe_app app;
        CHECK_THROWS_AS(app.set_palette(neutrino::palette{}), std::invalid_argument);
        CHECK_THROWS_AS(app.set_palette(palette_of(std::vector <neutrino::color>(257, sdlpp::colors::red))),
                        std::invalid_argument);
        CHECK_NOTHROW(app.set_palette(palette_of(std::vector <neutrino::color>(256, sdlpp::colors::red))));
    }

    TEST_CASE("a true colour screen keeps colours exactly; a number draws the palette's colour") {
        app_session session;
        probe.true_color = true;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        CHECK(app.get_pixel(5, 5) == neutrino::color{0, 0, 0, 255});
        draw_frame(session, [] {
            probe.self->draw_point(0, 0, neutrino::color{12, 34, 56, 78});
            probe.self->draw_point(1, 0, 4);
            probe.self->set_palette_color(4, neutrino::color{1, 2, 3, 255});
            probe.self->draw_point(2, 0, 4);
        });
        CHECK(app.get_pixel(0, 0) == neutrino::color{12, 34, 56, 78});
        CHECK(app.get_pixel(1, 0) == vga(4));  // drawn before the change: true colour keeps it
        CHECK(app.get_pixel(2, 0) == neutrino::color{1, 2, 3, 255});
        check_pixel(1, 0, vga(4));
        check_pixel(2, 0, 1, 2, 3);
        CHECK_THROWS_AS(static_cast <void>(app.get_index(0, 0)), std::runtime_error);
        CHECK_THROWS_AS(app.fade_palette(sdlpp::colors::black, 128), std::runtime_error);
    }

    TEST_CASE("set_true_color(false) keeps the 256-colour screen") {
        app_session session;
        auto app = std::make_unique<probe_app>();
        app->set_true_color();
        app->set_true_color(false);
        neutrino::simplex::detail::main_settings(64, 48, "256 colours").apply(*app);
        char name[] = "simplex-test";
        char* argv[] = {name, nullptr};
        void* state = nullptr;
        REQUIRE(neutrino::simplex::detail::start(&state, 1, argv, std::move(app)) == SDL_APP_CONTINUE);
        probe.self->draw_point(0, 0, 9);
        CHECK(probe.self->get_index(0, 0) == 9);
        neutrino::simplex::detail::quit(state);
    }

    TEST_CASE("a true colour screen takes the palette set for its numbers") {
        app_session session;
        probe.true_color = true;
        probe.palette = palette_of({sdlpp::colors::red, sdlpp::colors::blue});
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        draw_frame(session, [] { probe.self->draw_point(0, 0, 1); });
        CHECK(probe.self->get_pixel(0, 0) == sdlpp::colors::blue);
    }

    TEST_CASE("the screen goes up only when it changed; a palette change needs no upload") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        draw_frame(session, [] { probe.self->draw_point(0, 0, 4); });
        const std::uint64_t drawn = uploads(session);
        session.frame(frame_dt);
        CHECK(uploads(session) == drawn);
        draw_frame(session, [] { probe.self->set_palette_color(4, neutrino::color{1, 2, 3, 255}); });
        CHECK(uploads(session) == drawn);
        check_pixel(0, 0, 1, 2, 3);
        CHECK(app.get_pixel(0, 0) == neutrino::color{1, 2, 3, 255});
        CHECK(app.get_index(0, 0) == 4);
        draw_frame(session, [] { probe.self->draw_point(1, 0, 4); });
        CHECK(uploads(session) == drawn + 1);
    }

    TEST_CASE("cycle_palette turns a range of entries round, both ways") {
        app_session session;
        probe.palette = palette_of({sdlpp::colors::black, sdlpp::colors::red, sdlpp::colors::green,
                                    sdlpp::colors::blue, sdlpp::colors::white});
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        draw_frame(session, [] {
            probe.self->draw_point(1, 0, 1);
            probe.self->draw_point(2, 0, 2);
            probe.self->draw_point(3, 0, 3);
            probe.self->cycle_palette(1, 3);
        });
        CHECK(app.get_palette_color(1) == sdlpp::colors::blue);
        CHECK(app.get_palette_color(2) == sdlpp::colors::red);
        CHECK(app.get_palette_color(3) == sdlpp::colors::green);
        CHECK(app.get_palette_color(4) == sdlpp::colors::white);
        check_pixel(2, 0, 255, 0, 0);          // the pixel kept its entry; the colour moved
        draw_frame(session, [] { probe.self->cycle_palette(1, 3, -1); });
        CHECK(app.get_palette_color(1) == sdlpp::colors::red);
        CHECK(app.get_palette_color(3) == sdlpp::colors::blue);
        check_pixel(2, 0, sdlpp::colors::green);
    }

    TEST_CASE("fade_palette changes what is shown; the palette as set stays") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        draw_frame(session, [] {
            probe.self->clear(15);
            probe.self->fade_palette(sdlpp::colors::black, 255);
        });
        const std::uint64_t drawn = uploads(session);
        check_pixel(0, 0, 0, 0, 0);
        CHECK(app.get_pixel(0, 0) == vga(15));
        CHECK(app.get_palette_color(15) == vga(15));
        // A colour drawn is matched against the palette as set, not as shown.
        draw_frame(session, [] { probe.self->draw_point(1, 0, vga(4)); });
        CHECK(app.get_index(1, 0) == 4);
        // A change under a fade is shown faded.
        draw_frame(session, [] {
            probe.self->set_palette_color(15, sdlpp::colors::red);
            probe.self->fade_palette(sdlpp::colors::black, 128);
        });
        check_near(*neutrino::screenshot().get_pixel(0, 0), 127, 0, 0);
        draw_frame(session, [] { probe.self->fade_palette(sdlpp::colors::black, 0); });
        check_pixel(0, 0, 255, 0, 0);
        CHECK(uploads(session) == drawn + 1); // only the draw_point went up
    }

    TEST_CASE("the palette calls refuse entries outside 0-255") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        CHECK_THROWS_AS(app.set_palette_color(256, sdlpp::colors::red), std::runtime_error);
        CHECK_THROWS_AS(app.set_palette_color(-1, sdlpp::colors::red), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(app.get_palette_color(256)), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(app.get_palette_color(-1)), std::runtime_error);
        CHECK_THROWS_AS(app.cycle_palette(-1, 3), std::runtime_error);
        CHECK_THROWS_AS(app.cycle_palette(0, 256), std::runtime_error);
        CHECK_THROWS_WITH_AS(app.cycle_palette(5, 2), doctest::Contains("past"), std::runtime_error);
        CHECK_NOTHROW(app.cycle_palette(0, 255));
    }

    TEST_CASE("each shape's point form draws as its number form; a rectangle spans its two corners") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        using neutrino::point;
        using neutrino::rect;
        struct shape {
            const char* name;
            std::function <void(int)> numbers;  // drawn at x offset 0
            std::function <void(int)> points;   // drawn at x offset 32
        };
        auto& app = *probe.self;
        const std::vector <shape> shapes{
            {"line", [&](int c) { app.draw_line(2, 3, 20, 15, c); },
                     [&](int c) { app.draw_line(point{34, 3}, point{52, 15}, c); }},
            {"rect", [&](int c) { app.draw_rect(20, 15, 2, 3, c); },
                     [&](int c) { app.draw_rect(rect{34, 3, 18, 12}, c); }},
            {"rect fill", [&](int c) { app.draw_rect_fill(2, 15, 20, 3, c); },
                          [&](int c) { app.draw_rect_fill(rect{34, 3, 18, 12}, c); }},
            {"circle", [&](int c) { app.draw_circle(12, 12, 8, c); },
                       [&](int c) { app.draw_circle(point{44, 12}, 8, c); }},
            {"circle fill", [&](int c) { app.draw_circle_fill(12, 12, 8, c); },
                            [&](int c) { app.draw_circle_fill(point{44, 12}, 8, c); }},
            {"triangle", [&](int c) { app.draw_triangle(2, 2, 25, 8, 10, 20, c); },
                         [&](int c) { app.draw_triangle(point{34, 2}, point{57, 8}, point{42, 20}, c); }},
            {"triangle fill", [&](int c) { app.draw_triangle_fill(2, 2, 25, 8, 10, 20, c); },
                              [&](int c) { app.draw_triangle_fill(point{34, 2}, point{57, 8}, point{42, 20}, c); }},
            {"text", [&](int c) { app.draw_text(2, 3, "H", c, 2); },
                     [&](int c) { app.draw_text(point{34, 3}, "H", c, 2); }},
        };
        for (const auto& s : shapes) {
            CAPTURE(s.name);
            draw_frame(session, [&] {
                app.clear();
                s.numbers(3);
                s.points(3);
            });
            const auto left = entries(0, 0, 32, probe.height);
            CHECK(left == entries(32, 0, 32, probe.height));
            CHECK(std::count(left.begin(), left.end(), 3) > 10);
        }
        // Corners (2, 3) and (20, 15): the rectangle at (2, 3), 18 x 12, as the engine's draw_rect.
        draw_frame(session, [&] {
            app.clear();
            app.draw_rect_fill(20, 15, 2, 3, 6);
        });
        CHECK(app.get_index(2, 3) == 6);
        CHECK(app.get_index(10, 8) == 6);      // filled, not only its outline
        CHECK(app.get_index(19, 14) == 6);
        CHECK(app.get_index(20, 14) == 0);
        CHECK(app.get_index(19, 15) == 0);
        CHECK(app.get_index(1, 3) == 0);
        CHECK(app.get_index(2, 2) == 0);
    }

    TEST_CASE("a filled circle and a filled triangle cover their outlines") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        draw_frame(session, [&] {
            app.draw_circle(12, 12, 9, 3);
            app.draw_circle_fill(44, 12, 9, 4);
            app.draw_triangle(1, 26, 28, 30, 9, 46, 3);
            app.draw_triangle_fill(33, 26, 60, 30, 41, 46, 4);
        });
        const auto outline = entries(0, 0, 32, probe.height);
        const auto fill = entries(32, 0, 32, probe.height);
        int covered = 0;
        for (std::size_t i = 0; i < outline.size(); ++i) {
            if (outline[i] == 3) {
                CHECK(fill[i] == 4);
                ++covered;
            }
        }
        CHECK(covered > 40);
        CHECK(app.get_index(44, 12) == 4);     // and the inside
        CHECK(app.get_index(12, 12) == 0);
        CHECK(app.get_index(44, 34) == 4);
        CHECK(app.get_index(12, 34) == 0);
    }

    TEST_CASE("draw_text: '?' for what the font lacks, '\\n' starts a line, the scale enlarges each font pixel") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        const auto glyph = [&](int x, int y) { return entries(x, y, 8, 8); };
        draw_frame(session, [&] {
            app.draw_text(0, 0, "\xe4\xb8\x80", 15);  // U+4E00
            app.draw_text(8, 0, "?", 15);
            app.draw_text(16, 0, "\xc3\xa9", 15);     // U+00E9, in Code Page 437
            app.draw_text(24, 0, "A\nB", 15);
            app.draw_text(40, 0, "B", 15);
        });
        CHECK(glyph(0, 0) == glyph(8, 0));
        // Code Page 437's blocks: the full block lights its whole cell, the left half block
        // its four left columns.
        draw_frame(session, [&] { app.draw_text(48, 8, "\xe2\x96\x88\xe2\x96\x8c", 15); });
        CHECK(glyph(48, 8) == std::vector <std::uint8_t>(64, 15));
        const auto half = glyph(56, 8);
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(half[static_cast <std::size_t>(y * 8 + x)] == (x < 4 ? 15 : 0));
            }
        }
        const auto e_acute = glyph(16, 0);
        CHECK(e_acute != glyph(8, 0));
        CHECK(std::count(e_acute.begin(), e_acute.end(), 15) > 4);
        CHECK(glyph(24, 8) == glyph(40, 0));       // B on the next line, back at x 24
        CHECK(glyph(32, 0) == std::vector <std::uint8_t>(64, 0));

        draw_frame(session, [&] {
            app.clear();
            app.draw_text(0, 0, "A", 15, 2);
            app.draw_text(20, 0, "A", 15);
        });
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(app.get_index(x, y) == app.get_index(20 + x / 2, y / 2));
            }
        }
        CHECK_THROWS_AS(app.draw_text(0, 0, "A", 15, 0), std::runtime_error);

        // At a scale, the next character and the next line move by the scaled cell.
        draw_frame(session, [&] {
            app.clear();
            app.draw_text(0, 0, "AB\nC", 15, 2);
            app.draw_text(32, 0, "B", 15, 2);
            app.draw_text(48, 0, "C", 15, 2);
        });
        CHECK(entries(16, 0, 16, 16) == entries(32, 0, 16, 16));
        CHECK(entries(0, 16, 16, 16) == entries(48, 0, 16, 16));
    }

    TEST_CASE("draw_image: an indexed picture with the screen's palette keeps its entries, others take the nearest") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        auto opaque = neutrino::image::create_rgb(2, 1, sdlpp::pixel_format_enum::RGB888);
        REQUIRE(opaque.has_value());
        REQUIRE(opaque->fill(vga(4)).has_value());
        REQUIRE(opaque->fill_rect(neutrino::rect{1, 0, 1, 1}, neutrino::color{1, 169, 1, 255}).has_value());
        auto indexed = neutrino::image::create_rgb(4, 1, sdlpp::pixel_format_enum::INDEX8);
        REQUIRE(indexed.has_value());
        const neutrino::palette pal = neutrino::vga_palette();
        REQUIRE(indexed->set_palette(pal).has_value());
        // 16 and 248 are black, as entry 0 is: kept all the same, as palette cycling needs.
        indexed->pixels()[0] = 200;
        indexed->pixels()[1] = 201;
        indexed->pixels()[2] = 16;
        indexed->pixels()[3] = 248;
        draw_frame(session, [&] {
            app.clear(1);                      // not the entry the nearest colour is
            app.draw_image(3, 3, *opaque);
            app.draw_image(neutrino::point{10, 3}, *indexed);
            app.set_blend_mode(neutrino::blend_mode::add);
            app.draw_image(10, 5, *indexed);   // entries do not mix
            app.set_blend_mode(neutrino::blend_mode::none);
        });
        CHECK(app.get_index(3, 3) == 4);
        CHECK(app.get_index(4, 3) == 2);
        for (const int row : {3, 5}) {
            CAPTURE(row);
            CHECK(app.get_index(10, row) == 200);
            CHECK(app.get_index(11, row) == 201);
            CHECK(app.get_index(12, row) == 16);
            CHECK(app.get_index(13, row) == 248);
        }
        check_pixel(10, 3, vga(200));
        // A frame whose only change is a picture shows it.
        draw_frame(session, [&] { app.draw_image(20, 3, *indexed); });
        check_pixel(20, 3, vga(200));
    }

    TEST_CASE("draw_image keeps the entries of a picture made for the screen's palette, at startup or now") {
        app_session session;
        probe.palette = palette_of({sdlpp::colors::black, sdlpp::colors::red, sdlpp::colors::green,
                                    sdlpp::colors::blue, sdlpp::colors::black});
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        const auto indexed_picture = [](const neutrino::palette& pal, std::vector <std::uint8_t> entries) {
            auto made = neutrino::image::create_rgb(static_cast <int>(entries.size()), 1,
                                                    sdlpp::pixel_format_enum::INDEX8);
            REQUIRE(made.has_value());
            REQUIRE(made->set_palette(pal).has_value());
            std::copy(entries.begin(), entries.end(), made->pixels().begin());
            return std::move(*made);
        };
        // Made with the palette at startup: entry 4 is black, as entry 0 is.
        const neutrino::image startup = indexed_picture(
            palette_of({sdlpp::colors::black, sdlpp::colors::red, sdlpp::colors::green, sdlpp::colors::blue,
                        sdlpp::colors::black}), {1, 2, 4});
        draw_frame(session, [&] {
            app.clear(3);
            app.cycle_palette(1, 2);
            app.set_palette_color(4, sdlpp::colors::red);
            app.draw_image(0, 0, startup);
        });
        REQUIRE(app.get_palette_color(1) == sdlpp::colors::green);
        REQUIRE(app.get_palette_color(2) == sdlpp::colors::red);
        CHECK(app.get_index(0, 0) == 1);
        CHECK(app.get_index(1, 0) == 2);
        CHECK(app.get_index(2, 0) == 4);
        // Made with the palette as it is now: entry 4 is red, as entry 2 is.
        std::vector <neutrino::color> now;
        for (int i = 0; i < 5; ++i) {
            now.push_back(app.get_palette_color(i));
        }
        const neutrino::image current = indexed_picture(palette_of(now), {4, 1});
        // Made with another palette, or with the startup one but for an entry's alpha: by colour.
        const neutrino::image other = indexed_picture(
            palette_of({sdlpp::colors::blue, neutrino::color{1, 2, 3, 255}, sdlpp::colors::red}), {0, 1, 2});
        const neutrino::image see_through = indexed_picture(
            palette_of({neutrino::color{0, 0, 0, 0}, sdlpp::colors::red, sdlpp::colors::green, sdlpp::colors::blue,
                        sdlpp::colors::black}), {4});
        draw_frame(session, [&] {
            app.draw_image(0, 1, current);
            app.draw_image(0, 2, other);
            app.draw_image(0, 3, see_through);
        });
        CHECK(app.get_index(0, 1) == 4);
        CHECK(app.get_index(1, 1) == 1);
        CHECK(app.get_index(0, 2) == 3);
        CHECK(app.get_index(1, 2) == 0);
        CHECK(app.get_index(2, 2) == 2);
        CHECK(app.get_index(0, 3) == 0);
    }

    TEST_CASE("draw_image on a true colour screen draws an indexed picture in its colours") {
        app_session session;
        probe.true_color = true;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        auto indexed = neutrino::image::create_rgb(2, 1, sdlpp::pixel_format_enum::INDEX8);
        REQUIRE(indexed.has_value());
        const neutrino::palette pal = neutrino::vga_palette();
        REQUIRE(indexed->set_palette(pal).has_value());
        indexed->pixels()[0] = 200;
        indexed->pixels()[1] = 16;
        draw_frame(session, [&] {
            app.clear(neutrino::color{9, 9, 9, 255});
            app.draw_image(0, 0, *indexed);
        });
        CHECK(app.get_pixel(0, 0) == vga(200));
        CHECK(app.get_pixel(1, 0) == vga(16));
    }

    TEST_CASE("draw_image leaves out a picture's colour key, an indexed one's and a direct one's") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        auto indexed = neutrino::image::create_rgb(2, 1, sdlpp::pixel_format_enum::INDEX8);
        REQUIRE(indexed.has_value());
        const neutrino::palette pal = neutrino::vga_palette();
        REQUIRE(indexed->set_palette(pal).has_value());
        indexed->pixels()[0] = 0;
        indexed->pixels()[1] = 9;
        REQUIRE(indexed->set_color_key(0u).has_value());
        auto direct = neutrino::image::create_rgb(2, 1, sdlpp::pixel_format_enum::RGB888);
        REQUIRE(direct.has_value());
        REQUIRE(direct->fill(sdlpp::colors::magenta).has_value());
        REQUIRE(direct->fill_rect(neutrino::rect{1, 0, 1, 1}, vga(4)).has_value());
        REQUIRE(direct->set_color_key(sdlpp::colors::magenta).has_value());
        draw_frame(session, [&] {
            app.clear(2);
            app.draw_image(3, 3, *indexed);
            app.draw_image(3, 4, *direct);
        });
        CHECK(app.get_index(3, 3) == 2);
        CHECK(app.get_index(4, 3) == 9);
        CHECK(app.get_index(3, 4) == 2);
        CHECK(app.get_index(4, 4) == 4);
    }

    TEST_CASE("draw_image follows the pixel modes, as olcPixelGameEngine's DrawSprite") {
        app_session session;
        probe.true_color = true;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        auto picture = neutrino::image::create_rgb(2, 1, sdlpp::pixel_format_enum::RGBA32);
        REQUIRE(picture.has_value());
        REQUIRE(picture->fill(neutrino::color{200, 0, 0, 255}).has_value());
        REQUIRE(picture->fill_rect(neutrino::rect{1, 0, 1, 1}, neutrino::color{0, 0, 200, 128}).has_value());
        const neutrino::color under{0, 100, 0, 255};
        draw_frame(session, [&] {
            app.clear(under);
            app.draw_image(0, 0, *picture);           // olc's NORMAL: written as it is
            app.set_alpha_test(true);
            app.draw_image(0, 1, *picture);           // olc's MASK
            app.set_alpha_test(false);
            app.set_blend_mode(neutrino::blend_mode::blend);
            app.draw_image(0, 2, *picture);           // olc's ALPHA
            app.set_blend_mode(neutrino::blend_mode::none);
            app.set_draw_function([](int, int, const neutrino::color& drawn, const neutrino::color&) {
                return neutrino::color{drawn.r, 7, drawn.b, 255};
            });
            app.draw_image(0, 3, *picture);           // olc's CUSTOM
            app.set_draw_function({});
        });
        CHECK(app.get_pixel(0, 0) == neutrino::color{200, 0, 0, 255});
        CHECK(app.get_pixel(1, 0) == neutrino::color{0, 0, 200, 128});
        CHECK(app.get_pixel(0, 1) == neutrino::color{200, 0, 0, 255});
        CHECK(app.get_pixel(1, 1) == under);
        CHECK(app.get_pixel(0, 2) == neutrino::color{200, 0, 0, 255});
        check_near(app.get_pixel(1, 2), 0, 50, 100);
        CHECK(app.get_pixel(0, 3) == neutrino::color{200, 7, 0, 255});
        CHECK(app.get_pixel(1, 3) == neutrino::color{0, 7, 200, 255});
    }

    TEST_CASE("draw_image on 256 colours: a picture's alpha shows under the alpha test and blend") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        auto rgba = neutrino::image::create_rgb(2, 1, sdlpp::pixel_format_enum::RGBA32);
        REQUIRE(rgba.has_value());
        REQUIRE(rgba->fill(neutrino::color{0, 0, 0, 0}).has_value());
        REQUIRE(rgba->fill_rect(neutrino::rect{0, 0, 1, 1}, vga(4)).has_value());
        draw_frame(session, [&] {
            app.clear(2);
            app.set_alpha_test(true);
            app.draw_image(3, 3, *rgba);
            app.set_alpha_test(false);
            app.set_blend_mode(neutrino::blend_mode::blend);
            app.draw_image(3, 4, *rgba);
            app.set_blend_mode(neutrino::blend_mode::none);
        });
        CHECK(app.get_index(3, 3) == 4);
        CHECK(app.get_index(4, 3) == 2);       // the transparent pixel left the screen as it was
        CHECK(app.get_index(3, 4) == 4);
        CHECK(app.get_index(4, 4) == 2);
    }

    TEST_CASE("the blend modes mix a colour with the pixel under it") {
        app_session session;
        probe.true_color = true;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        // 200, 50, 0 at alpha 128 (a = 0.502) over 100, 100, 100.
        neutrino::blend_mode mode = neutrino::blend_mode::none;
        int r = 0, g = 0, b = 0;
        SUBCASE("none") { mode = neutrino::blend_mode::none; r = 200; g = 50; b = 0; }
        SUBCASE("blend") { mode = neutrino::blend_mode::blend; r = 150; g = 75; b = 50; }
        SUBCASE("add") { mode = neutrino::blend_mode::add; r = 200; g = 125; b = 100; }
        SUBCASE("mod") { mode = neutrino::blend_mode::mod; r = 78; g = 20; b = 0; }
        SUBCASE("mul") { mode = neutrino::blend_mode::mul; r = 128; g = 69; b = 50; }
        draw_frame(session, [&] {
            app.clear(neutrino::color{100, 100, 100, 255});
            app.set_blend_mode(mode);
            app.draw_point(1, 1, neutrino::color{200, 50, 0, 128});
        });
        check_near(app.get_pixel(1, 1), r, g, b);
    }

    TEST_CASE("alpha test, draw alpha and a draw function, as olcPixelGameEngine's MASK, SetPixelBlend and CUSTOM") {
        app_session session;
        probe.true_color = true;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        draw_frame(session, [&] {
            app.set_alpha_test(true);
            app.draw_point(1, 1, neutrino::color{255, 0, 0, 254});
            app.draw_point(2, 1, neutrino::color{255, 0, 0, 255});
            app.set_alpha_test(false);
            app.draw_point(3, 1, neutrino::color{255, 0, 0, 254});
        });
        CHECK(app.get_pixel(1, 1) == neutrino::color{0, 0, 0, 255});
        CHECK(app.get_pixel(2, 1) == neutrino::color{255, 0, 0, 255});
        CHECK(app.get_pixel(3, 1) == neutrino::color{255, 0, 0, 254});

        draw_frame(session, [&] {
            app.set_blend_mode(neutrino::blend_mode::blend);
            app.set_draw_alpha(128);
            app.draw_point(1, 2, neutrino::color{200, 0, 0, 255});
            app.set_draw_alpha(255);
            app.draw_point(2, 2, neutrino::color{200, 0, 0, 255});
            app.set_blend_mode(neutrino::blend_mode::none);
        });
        check_near(app.get_pixel(1, 2), 100, 0, 0);
        check_near(app.get_pixel(2, 2), 200, 0, 0);

        draw_frame(session, [&] {
            app.set_draw_function([](int x, int y, const neutrino::color& drawn, const neutrino::color& under) {
                return neutrino::color{static_cast <std::uint8_t>(x * 10), static_cast <std::uint8_t>(y * 10),
                                       drawn.b, static_cast <std::uint8_t>(under.a)};
            });
            app.draw_point(3, 4, neutrino::color{0, 0, 7, 255});
            app.set_draw_function({});
            app.draw_point(5, 5, neutrino::color{1, 2, 3, 255});
        });
        CHECK(app.get_pixel(3, 4) == neutrino::color{30, 40, 7, 255});
        CHECK(app.get_pixel(5, 5) == neutrino::color{1, 2, 3, 255});
    }

    TEST_CASE("on 256 colours a number ignores the pixel modes") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        draw_frame(session, [&] {
            app.set_blend_mode(neutrino::blend_mode::add);
            app.set_draw_alpha(10);
            app.draw_point(1, 1, 4);
            app.draw_point(1, 1, 4);
        });
        CHECK(app.get_index(1, 1) == 4);
    }

    TEST_CASE("the painter's set draws on 256 colours what an indexed canvas draws") {
        app_session session;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        auto canvas = neutrino::indexed_canvas::create(neutrino::dim{probe.width, probe.height});
        const neutrino::color orange{230, 120, 20, 255};
        for (int shape = 0; shape < painter_shapes; ++shape) {
            CAPTURE(shape);
            // A number as it is, and a colour as its nearest entry.
            for (const neutrino::simplex::screen_color c : {neutrino::simplex::screen_color(4),
                                                             neutrino::simplex::screen_color(orange)}) {
                CAPTURE(c.is_index());
                draw_frame(session, [&] {
                    app.clear(1);
                    draw_painter_shape(app, shape, c);
                });
                canvas.clear(1);
                draw_painter_shape(canvas, shape, c);
                int drawn = 0;
                for (int y = 0; y < probe.height; ++y) {
                    for (int x = 0; x < probe.width; ++x) {
                        CHECK(app.get_index(x, y) == canvas.get_index(x, y));
                        drawn += app.get_index(x, y) != 1 ? 1 : 0;
                    }
                }
                CHECK(drawn > 10);
            }
        }
    }

    TEST_CASE("the painter's set draws on true colour what an RGBA canvas draws; a number in its palette colour") {
        app_session session;
        probe.true_color = true;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        auto canvas = neutrino::rgba_canvas::create(neutrino::dim{probe.width, probe.height});
        const neutrino::color translucent{230, 120, 20, 140};
        app.set_blend_mode(neutrino::blend_mode::blend);
        canvas.set_blend_mode(neutrino::blend_mode::blend);
        for (int shape = 0; shape < painter_shapes; ++shape) {
            CAPTURE(shape);
            for (const neutrino::simplex::screen_color c : {neutrino::simplex::screen_color(4),
                                                             neutrino::simplex::screen_color(translucent)}) {
                CAPTURE(c.is_index());
                const neutrino::color as_colour = c.is_index() ? vga(4) : translucent;
                draw_frame(session, [&] {
                    app.clear(1);
                    draw_painter_shape(app, shape, c);
                });
                canvas.clear(vga(1));
                draw_painter_shape(canvas, shape, as_colour);
                int drawn = 0;
                for (int y = 0; y < probe.height; ++y) {
                    for (int x = 0; x < probe.width; ++x) {
                        CHECK(app.get_pixel(x, y) == canvas.get_pixel(x, y));
                        drawn += app.get_pixel(x, y) != vga(1) ? 1 : 0;
                    }
                }
                CHECK(drawn > 10);
            }
        }
    }

    TEST_CASE("on true colour cycle_palette turns what the numbers draw") {
        app_session session;
        probe.true_color = true;
        probe.palette = palette_of({sdlpp::colors::black, sdlpp::colors::red, sdlpp::colors::green,
                                    sdlpp::colors::blue, sdlpp::colors::white});
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        auto& app = *probe.self;
        draw_frame(session, [] {
            probe.self->draw_point(0, 0, 2);
            probe.self->cycle_palette(1, 3);
            probe.self->draw_point(1, 0, 2);
            probe.self->draw_point(2, 0, 1);
        });
        CHECK(app.get_pixel(0, 0) == sdlpp::colors::green);   // drawn before: true colour keeps it
        CHECK(app.get_pixel(1, 0) == sdlpp::colors::red);
        CHECK(app.get_pixel(2, 0) == sdlpp::colors::blue);
        CHECK(app.get_palette_color(4) == sdlpp::colors::white);
        draw_frame(session, [] {
            probe.self->cycle_palette(1, 3, -1);
            probe.self->draw_point(3, 0, 2);
        });
        CHECK(app.get_pixel(3, 0) == sdlpp::colors::green);
    }

    TEST_CASE("the screen is shown as it is: a translucent pixel is not blended with the window") {
        app_session session;
        probe.true_color = true;
        REQUIRE(session.init() == SDL_APP_CONTINUE);
        draw_frame(session, [] { probe.self->draw_point(0, 0, neutrino::color{200, 100, 50, 60}); });
        check_pixel(0, 0, 200, 100, 50);
    }
}
