//
// The real game, driven through its SDL callbacks (NEUTRINO_MAIN(krypton_egg), in ke_app.cc) on
// KE's data folder, for the tests that need the whole application.
//
#pragma once

#include <SDL3/SDL.h>

#include <neutrino/fs/directory.hh>

#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

// SDL's application callbacks, defined by NEUTRINO_MAIN(krypton_egg) in ke_app.cc. SDL_main.h
// declares them only for the translation unit that implements them.
extern "C" {
    SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[]);
    SDL_AppResult SDL_AppIterate(void* appstate);
    SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event);
    void SDL_AppQuit(void* appstate, SDL_AppResult result);
}

namespace ke_test {
    /// Whether @p folder is a KE data folder: it holds ke.rsc, in any case.
    inline bool has_data(const std::string& folder) {
        std::error_code error;
        return std::filesystem::is_directory(folder, error)
               && neutrino::directory::open(folder).exists("ke.rsc") == neutrino::entry_kind::file;
    }

    class session {
        public:
            ~session() {
                SDL_AppQuit(std::exchange(state, nullptr), SDL_APP_SUCCESS);
            }

            /// The game started on @p data_folder, as `ke <data folder>`.
            SDL_AppResult init(std::string data_folder) {
                m_data_folder = std::move(data_folder);
                char name[] = "ke";
                char* argv[] = {name, m_data_folder.data(), nullptr};
                return SDL_AppInit(&state, 2, argv);
            }

            /// One frame: the events queued since the last (scene transitions among them),
            /// then an iteration, as SDL's main loop runs them.
            SDL_AppResult frame() {
                SDL_Event ev;
                while (SDL_PollEvent(&ev)) {
                    if (SDL_AppEvent(state, &ev) != SDL_APP_CONTINUE) {
                        return SDL_APP_FAILURE;
                    }
                }
                return SDL_AppIterate(state);
            }

            /// A key going down and up, as SDL delivers them.
            void tap(SDL_Scancode scancode) {
                for (const bool down : {true, false}) {
                    SDL_Event ev{};
                    ev.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
                    ev.key.scancode = scancode;
                    ev.key.down = down;
                    SDL_AppEvent(state, &ev);
                    if (down) {
                        frame(); // the frame that samples the press
                    }
                }
            }

            void* state = nullptr;

        private:
            std::string m_data_folder;
    };
}
