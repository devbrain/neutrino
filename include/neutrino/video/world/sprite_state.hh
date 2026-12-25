//
// Created by igor on 05/07/2026.
//

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

#include <neutrino/neutrino_export.h>
#include <neutrino/detail/generic_handle.hh>
#include <neutrino/video/world/sprite_animation.hh>
#include <neutrino/video/world/sprite_appearance.hh>

namespace neutrino {
    namespace detail::handles {
        struct sprite_state_id_tag;
    }

    /**
     * @brief Opaque handle to a runtime sprite render state.
     *
     * A state is a playback cursor over a registered @ref sprite_animation. It has
     * no world position; callers provide position when drawing.
     */
    using sprite_state_id = detail::handles::generic_handle <detail::handles::sprite_state_id_tag>;

    /**
     * @brief Create a runtime state that plays a registered animation from zero.
     *
     * The internal sprite manager advances this state from the application update
     * loop; @ref sprite_state_appearance gives its current frame.
     *
     * @pre An application must be initialized.
     * @pre @p animation must identify a registered animation definition.
     */
    NEUTRINO_EXPORT sprite_state_id create_sprite_state(sprite_animation_id animation);

    /**
     * @brief Resolve the current appearance of a runtime state.
     *
     * The world renderer draws its visual for an animated tile.
     *
     * @pre @p state must identify a live sprite state.
     */
    NEUTRINO_EXPORT sprite_appearance sprite_state_appearance(sprite_state_id state);

    /**
     * @brief Unregister a runtime sprite state.
     *
     * Invalid or already-erased handles, and any handle once the application is torn
     * down, are ignored. Removing a state releases its reference to its animation.
     */
    NEUTRINO_EXPORT void unregister_sprite_state(sprite_state_id state);
}
