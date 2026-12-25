//
// Created by igor on 20/12/2026.
//

#pragma once

#include <functional>

#include <neutrino/application.hh>
#include <neutrino/input/input_snapshot.hh>

namespace neutrino::detail {
    /// @brief Engine-only hooks into an application, for the engine's own application kinds.
    struct application_internals {
        /// Called once per frame while the scene stack holds a scene, with the frame's elapsed
        /// seconds as SDL++ measured them (no clamp) and the frame's input snapshot without what
        /// the global actions took: after the global actions, before the fixed steps. Must not
        /// throw.
        using frame_hook = std::function <void(float dt, const input_snapshot& input)>;

        /// @brief Install (or, with an empty hook, remove) @p app's frame hook. The simplex
        ///        adapter runs its program's on_update from it, once per frame.
        static void set_frame_hook(application& app, frame_hook hook);

        /// @brief @p app's frames per second, as SDL++ counts them: over each second it has
        ///        run, 0 in its first.
        [[nodiscard]] static float frame_rate(const application& app) noexcept;

        /// @brief Whether @p app's window has the keyboard focus, as the window system last
        ///        reported it.
        [[nodiscard]] static bool has_focus(const application& app) noexcept;
    };
}
