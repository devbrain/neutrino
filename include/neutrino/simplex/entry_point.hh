#pragma once

/**
 * @file entry_point.hh
 * @brief SIMPLEX_MAIN(AppClass, width_px, height_px, title[, scale]): the program entry point
 *        for a neutrino::simplex::application subclass.
 *
 * Include in exactly one source file, where SIMPLEX_MAIN is used: it defines SDL's application
 * callbacks, and SDL's main header, included here, gives the program its main(). The callbacks
 * hand over to the engine.
 */

#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <neutrino/neutrino_export.h>
#include <neutrino/simplex/application.hh>

#ifndef SDL_MAIN_USE_CALLBACKS
#define SDL_MAIN_USE_CALLBACKS 1
#endif
#include <SDL3/SDL_main.h>

namespace neutrino::simplex::detail {
    /// @brief Logs that the program's application could not be made; @p what is null for an
    ///        exception that is not a std::exception.
    NEUTRINO_EXPORT void construction_failed(const char* what) noexcept;
    /// @brief Starts @p app: its engine application from its settings, then SDL, the window,
    ///        on_create. Settings that cannot start leave @p appstate null; otherwise ownership
    ///        passes to @p appstate first, as SDL calls the quit callback even when starting fails.
    NEUTRINO_EXPORT SDL_AppResult start(void** appstate, int argc, char* argv[],
                                        std::unique_ptr <application> app) noexcept;
    /// @brief One frame; a failure a callback recorded is reported as SDL_APP_FAILURE.
    NEUTRINO_EXPORT SDL_AppResult iterate(void* appstate) noexcept;
    /// @brief One SDL event.
    NEUTRINO_EXPORT SDL_AppResult handle_event(void* appstate, SDL_Event* event) noexcept;
    /// @brief Shuts the application down: on_destroy, the program's object, then the window
    ///        and SDL.
    NEUTRINO_EXPORT void quit(void* appstate) noexcept;

    /// SIMPLEX_MAIN's settings after the class: the canvas size and the window title, then
    /// optionally the scale. The macro applies them after the constructor, so they win over
    /// what it set; a scale left out leaves the constructor's (or the default, 1).
    class main_settings {
        public:
            main_settings(int width_px, int height_px, std::string title)
                : m_width_px(width_px), m_height_px(height_px), m_title(std::move(title)) {
            }

            main_settings(int width_px, int height_px, std::string title, float scale)
                : m_width_px(width_px), m_height_px(height_px), m_title(std::move(title)), m_scale(scale) {
            }

            void apply(application& app) && {
                app.set_canvas_size(m_width_px, m_height_px);
                app.set_title(std::move(m_title));
                if (m_scale) {
                    app.set_scale(*m_scale);
                }
            }

        private:
            int m_width_px;
            int m_height_px;
            std::string m_title;
            std::optional <float> m_scale;
    };

    /// The application is made and its settings applied here, inside the handler, so a
    /// constructor or a setter that throws fails startup instead of escaping into SDL.
    template<typename Factory>
    SDL_AppResult app_init(void** appstate, int argc, char* argv[], Factory&& create) noexcept {
        *appstate = nullptr;
        std::unique_ptr <application> app;
        try {
            app = create();
        } catch (const std::exception& error) {
            construction_failed(error.what());
            return SDL_APP_FAILURE;
        } catch (...) {
            construction_failed(nullptr);
            return SDL_APP_FAILURE;
        }
        return start(appstate, argc, argv, std::move(app));
    }
}

/// Include this header in exactly one source file, where SIMPLEX_MAIN is used:
/// SIMPLEX_MAIN(AppClass, width_px, height_px, title[, scale]). AppClass is default-constructed;
/// the settings go to its setters (simplex::application) after the constructor. They are
/// evaluated inside the initialization exception handler. The command line is the
/// application's arguments().
#define SIMPLEX_MAIN(AppClass, ...) \
    extern "C" SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[]) { \
        return neutrino::simplex::detail::app_init(appstate, argc, argv, [] { \
            auto app = std::make_unique<AppClass>(); \
            neutrino::simplex::detail::main_settings(__VA_ARGS__).apply(*app); \
            return app; \
        }); \
    } \
    extern "C" SDL_AppResult SDL_AppIterate(void* appstate) { \
        return neutrino::simplex::detail::iterate(appstate); \
    } \
    extern "C" SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event) { \
        return neutrino::simplex::detail::handle_event(appstate, event); \
    } \
    extern "C" void SDL_AppQuit(void* appstate, SDL_AppResult) { \
        neutrino::simplex::detail::quit(appstate); \
    }
