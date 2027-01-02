//
// A series' launcher run headless through its real SDL lifecycle, for the tutorials' tests: the
// frames, keys and mouse a test gives it, and the screenshots it takes.
//

#pragma once

#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <neutrino/application.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/texture/screenshot.hh>
#include <sdlpp/events/events.hh>

namespace tutorials_test {
    /// The folder the screenshots go to: NEUTRINO_TUTORIAL_SHOTS, empty when it is not set.
    [[nodiscard]] inline std::filesystem::path shots_folder() {
        const char* folder = std::getenv("NEUTRINO_TUTORIAL_SHOTS");
        return folder == nullptr ? std::filesystem::path{} : std::filesystem::path{folder};
    }

    /// A @p Launcher started as `<program> <arguments>`. Frames run as SDL's main loop runs
    /// them: the queued events first (scene transitions are events), then an iteration.
    ///
    /// It runs on the dummy drivers, the software renderer, unless NEUTRINO_TUTORIAL_SHOTS is set:
    /// then on SDL's offscreen driver with OpenGL, which draws as a GPU does, for the pictures.
    template <typename Launcher>
    class launcher_run {
        public:
            explicit launcher_run(std::vector <std::string> arguments)
                : m_arguments(std::move(arguments)) {
                if (!shots_folder().empty()) {
                    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
                    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "opengl", SDL_HINT_OVERRIDE);
                }
                m_arguments.insert(m_arguments.begin(), "launcher");
                std::vector <char*> argv;
                for (std::string& a : m_arguments) {
                    argv.push_back(a.data());
                }
                argv.push_back(nullptr);
                auto* base = neutrino::detail::application_access::base(m_app);
                base->init_sdl_();
                base->on_init(static_cast <int>(m_arguments.size()), argv.data());
            }

            ~launcher_run() {
                auto* base = neutrino::detail::application_access::base(m_app);
                base->on_quit();
                base->shutdown_sdl_();
            }

            launcher_run(const launcher_run&) = delete;
            launcher_run& operator =(const launcher_run&) = delete;

            /// @p n frames. A frame's time is the time since the previous iteration began, and
            /// sdlpp paces every iteration to the config's target_fps (60, the default), so each
            /// frame but the first after the start is longer than a fixed step (1/120 s) and runs
            /// at least one: the scenes act on a key in the frame it is pressed in, and 60 frames
            /// are about a second of the game's time. No key is pressed before the first frames().
            void frames(int n) {
                for (int i = 0; i < n && running(); ++i) {
                    SDL_Event e;
                    while (SDL_PollEvent(&e)) {
                        feed(e);
                    }
                    neutrino::detail::application_access::base(m_app)->on_iterate();
                }
            }

            /// A key pressed in one frame and let go in the next.
            void press(SDL_Scancode scancode) {
                key_down(scancode);
                frames(1);
                key_up(scancode);
                frames(1);
            }

            /// A key goes down, and stays down until key_up(); it is seen from the next frame.
            void key_down(SDL_Scancode scancode) {
                key(scancode, true);
            }

            /// A key held with key_down() is let go; it is seen from the next frame.
            void key_up(SDL_Scancode scancode) {
                key(scancode, false);
            }

            /// The mouse moves to @p x, @p y in render units (the window is twice as large), and
            /// one frame runs.
            void move(float x, float y) {
                warp(x, y);
                frames(1);
            }

            /// The mouse moves to @p x, @p y in render units, the left button goes down there, or
            /// up, and one frame runs. A drag is mouse_down(), move()s, mouse_up().
            void mouse_down(float x, float y) {
                button(x, y, true);
            }
            void mouse_up(float x, float y) {
                button(x, y, false);
            }

            /// A left click at @p x, @p y in render units: the mouse moves there, is pressed in one
            /// frame and let go in the next.
            void click(float x, float y) {
                move(x, y);
                mouse_down(x, y);
                mouse_up(x, y);
            }

            /// What the window shows, saved as <NEUTRINO_TUTORIAL_SHOTS>/<name>.bmp, at the
            /// window's size: twice the launcher's 640 x 360, as it scales them. Nothing is saved
            /// when NEUTRINO_TUTORIAL_SHOTS is not set.
            void shot(const std::string& name) {
                const std::filesystem::path folder = shots_folder();
                if (folder.empty()) {
                    return;
                }
                std::filesystem::create_directories(folder);
                neutrino::save_bmp(neutrino::screenshot(), folder / (name + ".bmp"));
            }

            [[nodiscard]] bool running() const {
                return m_app.is_running();
            }

        private:
            /// The launcher's window: the only one.
            [[nodiscard]] static SDL_Window* window() {
                int count = 0;
                SDL_Window** windows = SDL_GetWindows(&count);
                SDL_Window* const first = windows != nullptr && count > 0 ? windows[0] : nullptr;
                SDL_free(windows);
                REQUIRE(first != nullptr);
                return first;
            }

            void key(SDL_Scancode scancode, bool down) {
                SDL_Event e{};
                e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
                e.key.scancode = scancode;
                e.key.key = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
                e.key.down = down;
                feed(e);
            }

            /// The mouse moves to @p x, @p y in render units. The scenes read the pointer's position
            /// from SDL's mouse state, so SDL's mouse is warped there, which moves that state and
            /// queues the motion; the queued events are delivered at once.
            void warp(float x, float y) {
                SDL_WarpMouseInWindow(window(), 2 * x, 2 * y);
                SDL_Event e;
                while (SDL_PollEvent(&e)) {
                    feed(e);
                }
            }

            void button(float x, float y, bool down) {
                warp(x, y);
                SDL_Event e{};
                e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
                e.button.button = SDL_BUTTON_LEFT;
                e.button.down = down;
                e.button.clicks = 1;
                e.button.x = 2 * x;
                e.button.y = 2 * y;
                feed(e);
                frames(1);
            }

            void feed(const SDL_Event& e) {
                neutrino::detail::application_access::base(m_app)->on_event(sdlpp::event(e));
            }

            std::vector <std::string> m_arguments;
            Launcher m_app;
    };
}
