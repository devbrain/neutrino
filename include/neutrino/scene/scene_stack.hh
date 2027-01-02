/// @file scene_stack.hh
/// @brief The scene stack's calls: push, pop and replace a scene, and pin one above the stack.
///
/// The application is effectively a singleton, so they are free functions. They post a
/// request to the SDL event queue (applied on the next event pump), which makes them safe to
/// call from within scene callbacks and from any point in the frame.
///
/// push_scene, pop_scene and replace_scene also take a @ref neutrino::transition "transition": the
/// window's last frame drawn over the new scene until it ends, while the new scene is held
/// (transition.hh).

#pragma once

#include <memory>

#include <neutrino/neutrino_export.h>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/transition.hh>

namespace neutrino {
    /// @brief Push a new scene on top of the stack; one with pauses_below pauses the scenes below.
    NEUTRINO_EXPORT void push_scene(std::unique_ptr <base_scene> scene);
    /// @brief push_scene(), through @p t: the pushed scene is held until it ends.
    ///        ENFORCE: @p t holds one.
    NEUTRINO_EXPORT void push_scene(std::unique_ptr <base_scene> scene, transition t);
    /// @brief Pop the topmost scene, resuming the one below.
    NEUTRINO_EXPORT void pop_scene();
    /// @brief pop_scene(), through @p t: the scene the pop uncovers is held until it ends; a
    ///        pop that leaves no scene drops it. ENFORCE: @p t holds one.
    NEUTRINO_EXPORT void pop_scene(transition t);
    /// @brief Replace the topmost scene (pop + push as a single operation).
    NEUTRINO_EXPORT void replace_scene(std::unique_ptr <base_scene> scene);
    /// @brief replace_scene(), through @p t: the new scene is held until it ends.
    ///        ENFORCE: @p t holds one.
    NEUTRINO_EXPORT void replace_scene(std::unique_ptr <base_scene> scene, transition t);
    /// @brief Pin a scene above the stack, replacing the pinned scene if there is one.
    ///
    /// push_scene, pop_scene and replace_scene act on the stack below it; otherwise the pinned
    /// scene is the topmost scene, with all its flags: an FPS counter, a debug console. It takes
    /// no part in a transition and is drawn above it.
    NEUTRINO_EXPORT void pin_scene(std::unique_ptr <base_scene> scene);
    /// @brief Exit and destroy the pinned scene. A no-op when none is pinned.
    NEUTRINO_EXPORT void unpin_scene();
}
