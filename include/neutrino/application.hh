//
// Created by igor on 30/06/2026.
//

#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <neutrino/neutrino_export.h>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/video/texture/texture_loss_policy.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/device.hh>
#include <neutrino/window.hh>
#include <sdlpp/app/game_application.hh>
#include <sdlpp/input/gamepad.hh>

namespace neutrino {
    /// @brief How a fixed design-resolution surface is fitted to the drawable. Only consulted when
    /// @ref neutrino::application_config::logical_size "application_config::logical_size" is set.
    enum class scale_mode : std::uint8_t {
        letterbox,      ///< preserve aspect, pad with the clear color (black bars)
        integer_scale,  ///< preserve aspect, integer multiples only (crisp pixel art)
        overscan,       ///< preserve aspect, fill the drawable and crop the overflow
        stretch,        ///< fill the drawable, ignoring aspect
    };

    /// @brief Fixed-timestep pacing for the simulation. The sim advances in constant @ref period
    /// ticks, decoupled from the render/display rate: an accumulator runs as many ticks as the frame
    /// delta accrued. @ref max_substeps caps the catch-up after a stall (spiral-of-death guard) and
    /// @ref max_frame clamps a huge frame delta before it feeds the accumulator.
    struct fixed_step_config {
        sim_duration period{1.0f / 120.0f}; ///< Simulation tick length, in seconds.
        int          max_substeps = 5;      ///< Max sim steps per frame.
        sim_duration max_frame{0.25f};      ///< Per-frame dt clamp, in seconds.
    };

    using window_flags = sdlpp::window_flags; // sdlpp-ok

    class application;
    namespace detail {
        struct application_access;
        struct application_internals;
    }
    /// @brief Startup configuration for @ref application -- window geometry,
    /// presentation, and frame pacing. Passed once to the application
    /// constructor; every field has a usable default.
    struct application_config {
        /// Window title bar text.
        std::string title = "Neutrino Application";
        /// Initial window width, in window points.
        int width = 1280;
        /// Initial window height, in window points.
        int height = 720;
        /// SDL window flags applied at creation (resizable by default). Composes
        /// with @ref fullscreen and @ref high_pixel_density.
        window_flags flags = window_flags::resizable;
        /// Target frame rate the main loop paces to, in frames per second.
        int target_fps = 60;
        /// Present in lock-step with the display: 1 = on (default, no tearing),
        /// 0 = off, -1 = adaptive. Applied to the renderer at ready time.
        int vsync = 1;
        /// Open the window in fullscreen. Applied as an extra window flag at
        /// creation, so it composes with @ref flags (no need to set the
        /// fullscreen bit there as well).
        bool fullscreen = false;
        /// Fixed design resolution. Unset (default) selects *reflow*: scenes draw
        /// at the drawable's pixel size and a larger window shows more. Set selects
        /// *logical presentation*: scenes always draw in this coordinate space and
        /// SDL scales it to the drawable using @ref scale. See render_size().
        std::optional <dim> logical_size{};
        /// Fit mode for @ref logical_size; ignored in reflow mode.
        scale_mode scale = scale_mode::letterbox;
        /// How float draw coordinates reach SDL (see @ref pixel_snap). Integer-scaled pixel art
        /// usually wants pixel_snap::logical; the default passes fractions through untouched.
        pixel_snap snap = pixel_snap::off;
        /// Render at the drawable's native (HiDPI) pixel resolution instead of in
        /// scaled window points. Input still arrives in window points — map it into
        /// render space with neutrino::to_render_coords().
        bool high_pixel_density = false;
        /// Fixed-timestep pacing for the simulation (see @ref fixed_step_config). The default
        /// 120 Hz tick decouples the sim from the display rate and keeps physics deterministic.
        fixed_step_config fixed{};
        /// What a render reset that loses textures costs (see @ref texture_loss_policy): by
        /// default textures are rebuilt by their producers and restorers, and one without is
        /// lost, which ends the application.
        texture_loss_policy texture_loss = texture_loss_policy::producers;
        /// Who makes the game ("Example Games"), and the game's name ("Sky Duel"): they name
        /// the player's own files (user_storage.hh), and are told to the system as the
        /// application's creator and name (the app's name in the desktop's audio mixer,
        /// for one). Set both or neither: without them the game has no user storage.
        /// As they name the save folder, each holds only ASCII letters, digits, spaces, '-'
        /// and '_', does not start or end with a space, and is not a name Windows reserves
        /// (CON, NUL, COM1, ...); the constructor checks it (ENFORCE). Never change them once
        /// the game is out: the saves stay in the folder the old names gave.
        std::string organization{};
        /// See @ref organization.
        std::string application_name{};
    };

    /// @brief Base class for a Neutrino game: owns the window, renderer, main
    /// loop, input state, and the scene stack.
    ///
    /// Subclass it and override the protected template-method hooks (@ref ready, @ref teardown,
    /// @ref event, @ref resize_scene, the gamepad callbacks, and @ref create_initial_scene); the
    /// engine drives them. Game logic and drawing live in scenes (see base_scene): every
    /// application runs at least one, create_initial_scene() is the one hook a subclass must
    /// implement, and the application quits when the scene stack empties. Construct with an
    /// @ref application_config to customize the window and presentation.
    ///
    /// The SDL application machinery is a PRIVATE base: its API is not part of
    /// neutrino's. Input is read from the @ref input_snapshot handed to
    /// base_scene::fixed_update(); the entry point (NEUTRINO_MAIN) and test harnesses reach the
    /// base through detail::application_access.
    class NEUTRINO_EXPORT application : private sdlpp::game_application { // sdlpp-ok
        friend struct detail::application_access;
        friend struct detail::application_internals; // the engine's own hooks (src/)

        public:
            application();
            explicit application(const application_config& cfg);
            ~application() override;

            // The few base members that ARE engine API, re-exported by the base's injected name.

            /// Ask the application to stop: flags it as stopping; the main loop ends after the
            /// current callback and shutdown (teardown(), then the engine) follows.
            using game_application::quit;
            /// True until quit() has been requested (or startup failed).
            using game_application::is_running;
            /// Is the window fullscreen? As neutrino::is_fullscreen(): the window system's answer,
            /// now.
            using game_application::is_fullscreen;
            /// Switch between fullscreen and windowed at the start of the next cycle: as
            /// neutrino::toggle_fullscreen(), which documents the rules.
            void toggle_fullscreen();

        protected:
            // Inside a class derived from application, an unqualified get_renderer() finds this
            // base member by class-scope lookup BEFORE the free neutrino:: function; were it left
            // private, such calls would fail access checking instead of falling back.
            // Re-exported here: it returns the same object as the free function. The window is
            // not: it is the engine's (window.hh), and a call to get_window() fails access
            // checking on purpose.
            using game_application::get_renderer;

            /// @brief One-time setup hook, called once after the window,
            /// renderer, services, and input subsystems are up but before the
            /// first frame and before create_initial_scene(). Override to load
            /// assets or configure global state. Default: no-op.
            virtual void ready() {}

            /// @brief The program's arguments after its name, as given on the command line:
            ///        `neutrino_tutorials 6` gives {"6"}. Set before ready(), so ready(),
            ///        create_initial_scene() and everything after can read them; empty when the
            ///        program was given none.
            [[nodiscard]] const std::vector <std::string>& arguments() const noexcept;

            /// @brief One-time release hook -- the counterpart to @ref ready.
            ///
            /// Called once during shutdown, **after** the scene stack has been finished (so no
            /// scene can still reach what is released here) and **before** the engine's own
            /// resource cache, renderer, window and audio go away. This is the only point at
            /// which a subclass can destroy GPU- or audio-backed resources it owns with the
            /// services those resources unregister through still alive.
            ///
            /// Without it, anything a subclass holds *by value as a member* is destroyed in its
            /// own destructor -- which runs after the base class has already torn the renderer
            /// down, so a texture handle is released against a dead device. That failure is
            /// silent on a clean exit path and only shows up under valgrind or as a crash on
            /// quit, so releasing here rather than in the destructor is not optional for
            /// anything holding GPU or audio resources.
            ///
            /// Called on every shutdown path that reached @ref ready, including quit() -- and
            /// only those. Startup can fail before that point (a window or renderer that could not
            /// be created), and SDL calls the quit path regardless; this hook is skipped then,
            /// because the services it promises were never published and the subclass never built
            /// anything to release. Default: no-op. Must not throw; an escaping exception is
            /// logged and swallowed.
            ///
            /// @note @ref ready having thrown partway does NOT skip it: whatever that call
            ///       allocated before failing still needs releasing, and the services are up.
            virtual void teardown() {}
            /// @brief Raw SDL event hook, called after input/gamepad bookkeeping and
            /// render-space resize delivery. Default: dispatch scene transitions and
            /// events to the scene stack. A scene that throws there (in handle_event(), or in
            /// a scene change applied here) ends the application: the exception is
            /// logged and leaves through the entry point. Override to replace scene
            /// dispatch; explicitly call application::event(e) to retain it.
            /// Ignored scene-transition requests are reclaimed at shutdown. Exceptions
            /// from overrides propagate to the application entry point.
            virtual void event(const neutrino::event& e);
            /// @brief Render-space size change, deduplicated by the final event wrapper.
            /// Default: notify the active scene and the pinned scene. A scene that throws in
            /// on_resize() ends the application: logged, then it leaves through the entry point. Override
            /// to replace that delivery; call the base implementation to retain it.
            /// Scene activation delivers its initial size separately. A custom application
            /// can query render_size() in ready() for its initial size. Exceptions from
            /// overrides propagate to the application entry point.
            virtual void resize_scene(dim size);

            /// @brief Called when a gamepad is connected (also once per pad
            /// already plugged in at startup). gamepad_index is the stable
            /// player slot used by gamepad_button / gamepad_axis; a
            /// reconnected pad reuses the lowest free slot.
            virtual void on_gamepad_connected([[maybe_unused]] int gamepad_index) {}
            /// @brief Called when a gamepad is disconnected. The slot keeps
            /// its index and reads as "nothing pressed" until reused.
            virtual void on_gamepad_disconnected([[maybe_unused]] int gamepad_index) {}

            /// @brief The window's close button, or the system, asks the program to quit: SDL's
            /// quit request, which a SIGINT or a SIGTERM also sends. Return true to quit, false
            /// to go on running (to ask "save first?", say). Not asked when the program calls
            /// quit() itself. Default: true. An exception from it ends the application, as one
            /// from event() does.
            virtual bool on_close_requested() { return true; }

            /// @brief Provide the first scene of the game. Called once after
            /// ready(); the scene is pushed synchronously, so the stack is
            /// populated before the first frame. Required: every application has
            /// a scene. Returning nullptr fails startup, and so does a throwing
            /// on_enter: a scene that throws ends the application.
            virtual std::unique_ptr <base_scene> create_initial_scene() = 0;
        private:
            // SDL application plumbing (overrides of the private base), configured through
            // application_config rather than by subclasses.
            /// Keeps the arguments for arguments(); the window does not exist yet.
            void on_config(int argc, char* argv[]) final;
            sdlpp::window_config get_window_config() final; // sdlpp-ok
            void on_ready() final;
            void on_update(float dt) final;
            void on_render(renderer& r) final;
            void handle_event(const neutrino::event& e) final;
            void on_low_memory() final;
            /// Quits unless on_close_requested() says otherwise.
            void on_quit_requested() final;
            void on_quit() noexcept final;
            /// @brief Build this frame's input snapshot from the tracked input state (pointer mapped
            /// into render space, mouse-button edge/held), sampled once per frame for update_scene.
            [[nodiscard]] input_snapshot sample_input();
            /// @brief Drive the scene stack for one frame: the global actions, the engine's frame
            /// hook (application_internals), then the fixed-step scheduler: up to
            /// fixed_step_config::max_substeps ticks, input edges on the first only; a frame that
            /// runs none keeps its edges for the next tick that runs. A scene
            /// exception is logged and ends the application. Quits when the stack is empty.
            void update_scene(float dt, const input_snapshot& input);
            /// @brief Render the scene stack. A scene exception is logged and ends the
            /// application.
            void render_scene();
        private:
            struct impl;
            std::unique_ptr <impl> m_pimpl;
    };

    namespace detail {
        /// @brief Reaches an application's private SDL base. For the entry point (NEUTRINO_MAIN),
        ///        the simplex adapter and test harnesses only -- not game code.
        struct application_access {
            [[nodiscard]] static sdlpp::abstract_application* base(application& app) noexcept { // sdlpp-ok
                return &app;
            }
        };
    }
}
