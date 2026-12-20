//
// Created by igor on 18/10/2026.
//

#pragma once

#include <exception>
#include <memory>
#include <string>
#include <neutrino/application.hh>
#include <optional>
#include <neutrino/video/texture/texture.hh>

namespace neutrino::simplex {
    class NEUTRINO_EXPORT application;

    namespace detail {
        // Runs a simplex::application on the engine. The canvas and the user's lifecycle live
        // here. The program's on_update runs once per frame, as olcPixelGameEngine's does: the
        // engine's frame hook (application_internals) calls run_update() with the frame's
        // elapsed time and input. create_initial_scene() installs a simplex_scene, whose render
        // presents the canvas. ready() makes that scene and runs on_create as it, so the painter
        // state the user sets there is the scene's, and lasts into its updates (R48).
        class NEUTRINO_EXPORT application_adapter : public neutrino::application {
            public:
                application_adapter(simplex::application* owner, int width_px, int height_px,
                                    const std::string& title, float scale = 1.0f);

                using neutrino::application::arguments;

                // The frame's on_update, drawing into the canvas. Never throws: a failure stops
                // the application and is kept for rethrow_failure().
                void run_update(float dt, const input_snapshot& input) noexcept;
                // Draw the canvas to the current target. Never throws: a failure stops the
                // application and is kept for rethrow_failure().
                void present() noexcept;
                // The simplex scene entered / left the scene stack: on_update runs as it while
                // it is there, and not at all once it left (a program that popped or replaced
                // it).
                void scene_entered(base_scene* scene) noexcept;
                void scene_exited() noexcept;
                // Throw the first failure recorded since the last call, if any. The simplex
                // entry point calls this after every iteration to report it as SDL_APP_FAILURE.
                void rethrow_failure();

            protected:
                void ready() override;
                void teardown() override;
                std::unique_ptr <base_scene> create_initial_scene() override;

            private:
                enum class lifecycle { idle, creating, running, stopped, destroyed };

                void stop() noexcept;
                void fail(std::exception_ptr error) noexcept;

                simplex::application* m_owner;
                dim m_canvas_size;
                std::optional<neutrino::texture> m_canvas;
                // Made in ready(), so on_create runs as it; create_initial_scene() hands it over.
                std::unique_ptr <base_scene> m_scene;
                // That scene while it is on the scene stack (scene_entered() to scene_exited():
                // the stack calls on_exit before it destroys a scene); on_update runs as it.
                base_scene* m_running_scene = nullptr;
                lifecycle m_state = lifecycle::idle;
                std::exception_ptr m_failure;
        };
    }
}
