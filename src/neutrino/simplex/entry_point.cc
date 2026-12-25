//
// Created by igor on 20/12/2026.
//
// SIMPLEX_MAIN's callbacks, on the engine's side: the program's source file sees SDL's main
// header and these, not the SDL++ application they drive.

// The program's own source file, where SIMPLEX_MAIN is, defines main(); not this one.
#define SDL_MAIN_NOIMPL

#include <exception>
#include <memory>
#include <utility>

#include <neutrino/simplex/entry_point.hh>
#include <sdlpp/app/entry_point.hh>
#include <failsafe/logger.hh>

#include "simplex/detail/application_access.hh"
#include "simplex/detail/application_adapter.hh"

namespace neutrino::simplex::detail {
    namespace {
        // Logs "<what failed>: <why>"; a null @p why is an exception that is not a
        // std::exception. Reporting must not throw into SDL.
        void report(const char* what_failed, const char* why) noexcept {
            try {
                LOG_ERROR(std::string(what_failed) + ": " + (why != nullptr ? why : "unknown exception"));
            } catch (...) {
            }
        }
    }

    void construction_failed(const char* what) noexcept {
        report("Simplex application construction failed", what);
    }

    SDL_AppResult start(void** appstate, int argc, char* argv[], std::unique_ptr <application> app) noexcept {
        // Settings that cannot start fail here, before SDL starts and before ownership is
        // published: the application is destroyed with nothing of SDL to shut down.
        *appstate = nullptr;
        try {
            application_access::launch(*app);
        } catch (const std::exception& error) {
            report("Simplex application startup failed", error.what());
            return SDL_APP_FAILURE;
        } catch (...) {
            report("Simplex application startup failed", nullptr);
            return SDL_APP_FAILURE;
        }
        // Publish ownership before initialization: SDL calls AppQuit even when SDL or the
        // renderer fails to initialize.
        sdlpp::abstract_application* runtime = application_access::runtime(*app); // sdlpp-ok
        *appstate = app.release();
        return sdlpp::detail::app_init(runtime, argc, argv); // sdlpp-ok
    }

    namespace {
        // A callback's failure was recorded and the application stopped: report it, as
        // SDL_APP_FAILURE; otherwise @p result. @p where names the SDL callback.
        SDL_AppResult reported(application& app, SDL_AppResult result, const char* where) noexcept {
            try {
                application_access::adapter(app).rethrow_failure();
            } catch (const std::exception& error) {
                report(where, error.what());
                return SDL_APP_FAILURE;
            } catch (...) {
                report(where, nullptr);
                return SDL_APP_FAILURE;
            }
            return result;
        }
    }

    SDL_AppResult iterate(void* appstate) noexcept {
        if (appstate == nullptr) {
            return SDL_APP_FAILURE;
        }
        auto& app = *static_cast <application*>(appstate);
        const SDL_AppResult result = sdlpp::detail::app_iterate(application_access::runtime(app)); // sdlpp-ok
        return reported(app, result, "Error in iterate");
    }

    SDL_AppResult handle_event(void* appstate, SDL_Event* event) noexcept {
        if (appstate == nullptr) {
            return SDL_APP_FAILURE;
        }
        auto& app = *static_cast <application*>(appstate);
        // An event can run a callback too (on_close_requested), and the application stops
        // after it: its failure is reported here, or never.
        const SDL_AppResult result =
            sdlpp::detail::app_handle_event(application_access::runtime(app), event); // sdlpp-ok
        return reported(app, result, "Error in an event");
    }

    void quit(void* appstate) noexcept {
        std::unique_ptr <application> app(static_cast <application*>(appstate));
        if (!app) {
            return;
        }
        application_access::runtime(*app)->on_quit();
        // Destroy the user object, then its adapter/window/renderer. The adapter's
        // abstract_application base releases its SDL init guard last. (SDL++'s own app_quit
        // would shut SDL down before these destructors.)
    }
}
