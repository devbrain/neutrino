//
// Created by igor on 20/11/2026.
//

#pragma once

#include <neutrino/scene/base_scene.hh>

namespace neutrino::detail {
    /**
     * @brief The scene manager's way to a scene's context, its layers, its scene canvas, its
     *        compositor and its painter state, which base_scene keeps private.
     *
     * A friend of base_scene, so the public header needs only forward declarations of
     * detail::layer_stack, detail::scene_canvas and detail::painter_state_stack.
     */
    struct scene_context_access {
        /// @brief The layers of @p scene: null if it declared none, or if @p scene is null.
        [[nodiscard]] static layer_stack* layer_stack_of(base_scene* scene) noexcept;

        /// @brief The UIs of @p scene: null if it declared none, if @p scene is null, or
        ///        without the UI subsystem.
        [[nodiscard]] static scene_uis* uis_of(base_scene* scene) noexcept;

        /// @brief The scene canvas of @p scene: null if @p scene is null.
        [[nodiscard]] static scene_canvas* scene_canvas_of(base_scene* scene) noexcept;

        /// @brief The compositor of @p scene: null if @p scene is null.
        [[nodiscard]] static const compositor* compositor_of(base_scene* scene) noexcept;

        /// @brief The painter state and saves of @p scene: null if @p scene is null.
        [[nodiscard]] static painter_state_stack* painter_state_stack_of(base_scene* scene) noexcept;

        /// @brief Reads @p scene's flags() as it enters the stack: they are its flags for as
        ///        long as it is there.
        static void fix_flags(base_scene& scene);

        /// @brief The flags @p scene entered the stack with. Throws unless it has entered and its
        ///        flags() still returns them.
        [[nodiscard]] static scene_flags flags_of(const base_scene& scene);

        /// @brief Whether the scene manager has @p scene paused.
        [[nodiscard]] static bool paused(const base_scene& scene) noexcept;
        static void set_paused(base_scene& scene, bool paused) noexcept;
    };
}
