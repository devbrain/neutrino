//
// Created by igor on 05/07/2026.
//

#pragma once

/**
 * @file sprite_builders.hh
 * @brief The old sprite layer's builder functions: an appearance from a registered visual,
 *        and a timed animation frame from an appearance. Internal: the world's tileset bundle
 *        builds its tiles' animations with them, until the world renderer moves to the new
 *        sprite layer and the old one goes.
 */

#include <neutrino/video/flip_mode.hh>
#include <neutrino/video/world/sprite_animation.hh>
#include <neutrino/video/world/sprite_appearance.hh>
#include <neutrino/video/world/sprite_sheet.hh>

namespace neutrino {
    /**
     * @brief Build a render appearance from a registered visual reference.
     */
    sprite_appearance make_sprite_appearance(
        sprite_visual_ref visual,
        flip_mode flip = flip_mode::none,
        bool visible = true);

    /**
     * @brief Build one timed animation frame from an appearance.
     *
     * @pre @p duration must be positive.
     */
    sprite_animation_frame make_sprite_animation_frame(
        sprite_appearance appearance,
        sprite_animation_duration duration);
}
