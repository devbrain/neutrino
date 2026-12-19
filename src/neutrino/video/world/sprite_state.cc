//
// Created by igor on 05/07/2026.
//

#include <neutrino/video/world/sprite_state.hh>

#include "services/service_access.hh"
#include "video/world/sprites_manager.hh"

namespace neutrino {
    sprite_state_id create_sprite_state(sprite_animation_id animation) {
        return require_sprites_manager().create(animation);
    }

    sprite_appearance sprite_state_appearance(sprite_state_id state) {
        return require_sprites_manager().appearance(state);
    }

    void unregister_sprite_state(sprite_state_id state) {
        erase_if_live(state, maybe_sprites_manager());
    }
}
