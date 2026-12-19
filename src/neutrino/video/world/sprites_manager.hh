//
// Created by igor on 05/07/2026.
//

#pragma once

#include <cstdint>

#include <neutrino/video/world/sprite_animation.hh>
#include <neutrino/video/world/sprite_sheet.hh>
#include <neutrino/video/world/sprite_state.hh>

#include "resource_registry.hh"

namespace neutrino {
    namespace detail {
        /**
         * @brief Runtime render state: a playback cursor over @ref animation.
         */
        struct sprite_state_record {
            sprite_animation_id animation;
            sprite_animation_duration elapsed{0.0f};
        };
    }

    /**
     * @brief Internal owner of sprite resources and render states.
     *
     * The manager stores sprite sheets, animation definitions, and lightweight
     * playback states. It does not own world objects, positions, or physics state.
     */
    class sprites_manager {
        public:
            /**
             * @brief Store a sheet and return its opaque handle.
             */
            sprite_sheet_id create(sprite_sheet sheet);

            /**
             * @brief Resolve a const registered sheet.
             *
             * @pre @p id must identify a sheet stored in this manager.
             */
            const sprite_sheet& get(sprite_sheet_id id) const;

            /**
             * @brief Remove a registered sheet if present.
             *
             * @pre No registered animation frame may reference it.
             */
            void erase(sprite_sheet_id id);

            /**
             * @brief Does any registered sprite sheet use this texture atlas?
             */
            [[nodiscard]] bool uses(atlas_id id) const;

            /**
             * @brief Store an animation definition and return its opaque handle.
             */
            sprite_animation_id create(sprite_animation animation);

            /**
             * @brief Resolve a registered animation definition.
             *
             * @pre @p id must identify an animation stored in this manager.
             */
            const sprite_animation& get(sprite_animation_id id) const;

            /**
             * @brief Remove a registered animation if present.
             *
             * @pre No runtime state may be playing it.
             */
            void erase(sprite_animation_id id);

            /**
             * @brief Does any runtime state use this animation?
             */
            [[nodiscard]] bool uses(sprite_animation_id id) const;

            /**
             * @brief Create a state that plays a registered animation from zero.
             *
             * @pre @p animation must identify an animation stored in this manager.
             */
            sprite_state_id create(sprite_animation_id animation);

            /**
             * @brief Resolve the appearance currently represented by a state.
             *
             * @pre @p id must identify a state stored in this manager.
             */
            [[nodiscard]] sprite_appearance appearance(sprite_state_id id) const;

            /**
             * @brief Advance every sprite state.
             */
            void update(sprite_animation_duration dt);

            /**
             * @brief Remove a state if present.
             */
            void erase(sprite_state_id id);

            /**
             * @brief Does any registered animation use this sheet?
             */
            [[nodiscard]] bool uses(sprite_sheet_id id) const;

        private:
            void validate_sheet(const sprite_sheet& sheet) const;
            void validate_appearance(const sprite_appearance& appearance) const;
            void validate_animation(const sprite_animation& animation) const;

            detail::resource_registry <sprite_sheet_id, sprite_sheet> m_sheets;
            detail::resource_registry <sprite_animation_id, sprite_animation> m_animations;
            detail::resource_registry <sprite_state_id, detail::sprite_state_record> m_states;
    };
}
