//
// Created by igor on 16/12/2026.
//

#pragma once

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/transition.hh>

#include "video/texture/texture_handle.hh"

namespace neutrino::detail {
    /**
     * @brief A transition while it runs (painter.md §2.19): the transition, its old picture
     *        and the scene it holds.
     *
     * The scene manager makes one at a change given a transition, and drops it when the
     * transition ends: the old picture goes back to the pool with it. Move-only.
     */
    class running_transition {
        public:
            /// @brief @p t over @p scene, with @p picture, a live handle, as its old picture.
            running_transition(transition t, texture_handle picture, base_scene* scene) noexcept;

            /// @brief The scene held while it runs: the new scene of the change.
            [[nodiscard]] base_scene* scene() const noexcept;
            /// @brief The transition's update(); what it throws passes through.
            void update(sim_duration dt);
            /// @brief The transition's finished(); what it throws passes through.
            [[nodiscard]] bool finished() const;
            /**
             * @brief The transition's draw(), into the target bound now, which shows the
             *        scene's picture: its canvas, or the target it draws straight into (R44).
             *        The old picture covers the render area of that target. The painter state
             *        is the caller's to set; what draw() throws passes through.
             */
            void draw() const;
        private:
            transition m_transition;
            texture_handle m_picture;
            base_scene* m_scene;
    };
}
