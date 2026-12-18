//
// Created by igor on 18/12/2026.
//

#pragma once

#include <cstddef>
#include <unordered_map>
#include <vector>

#include <neutrino/video/sprite/sprite.hh>

namespace neutrino {
    /// A sprite as the registry keeps it: its frames, checked, and where each ends.
    struct registered_sprite {
        /// @p frames: at least one, checked by the caller.
        registered_sprite(std::vector <sprite_frame> frames_, sprite_loop loop_);

        /// The frame shown @p elapsed after the start (sprite_frame_at()); @p elapsed is finite
        /// and not negative.
        [[nodiscard]] std::size_t frame_at(sim_duration elapsed) const;
        /// The frames' durations added up: where a looping sprite starts again. Infinite for a
        /// still.
        [[nodiscard]] sim_duration duration() const noexcept;
        /// Frame @p i. @throws std::runtime_error when it is out of range.
        [[nodiscard]] const sprite_frame& frame(std::size_t i) const;

        std::vector <sprite_frame> frames;
        sprite_loop loop;
        /// Where frame i ends, from the start. Added up in sim_duration, the type a game adds its
        /// dt up in, so the last is the very duration reported, and where the sprite starts again.
        std::vector <sim_duration> ends;
    };

    /// The sprites of the application (sprite_layer_plan.md S6), by id.
    class sprite_registry {
        public:
            [[nodiscard]] sprite_id add(registered_sprite&& s);
            /// @throws std::runtime_error for an unknown id.
            [[nodiscard]] const registered_sprite& get(sprite_id id) const;
            /// Erase @p id; an unknown id is ignored.
            void erase(sprite_id id);
        private:
            std::unordered_map <sprite_id, registered_sprite> m_sprites;
    };
}
