//
// Created by igor on 05/07/2026.
//

#include "video/world/sprite_builders.hh"

#include <failsafe/enforce.hh>

namespace neutrino {
    sprite_appearance make_sprite_appearance(
        sprite_visual_ref visual,
        flip_mode flip,
        bool visible) {
        return sprite_appearance{
            .visual = visual,
            .flip = flip,
            .visible = visible
        };
    }

    sprite_animation_frame make_sprite_animation_frame(
        sprite_appearance appearance,
        sprite_animation_duration duration) {
        ENFORCE(duration > sprite_animation_duration::zero());
        return sprite_animation_frame{
            .appearance = appearance,
            .duration = duration
        };
    }
}
