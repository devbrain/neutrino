//
// Created by igor on 18/12/2026.
//

#pragma once

/**
 * @file sprite_instance.hh
 * @brief @ref neutrino::sprite_instance "sprite_instance": a sprite playing, advanced by the game,
 *        and @ref neutrino::sprite_event "sprite_event", what an advance did.
 */

#include <cstddef>
#include <cstdint>

#include <neutrino/neutrino_export.h>
#include <neutrino/durations.hh>
#include <neutrino/detail/enum.hh>
#include <neutrino/video/sprite/sprite.hh>

namespace neutrino {
    /// @brief What one sprite_instance::advance() did; several can happen in one advance.
    enum class sprite_event : std::uint8_t {
        none          = 0,       ///< nothing: the same frame, no end reached
        frame_changed = 1u << 0, ///< the frame shown is another than before the advance
        looped        = 1u << 1, ///< a looping sprite passed its end and started again
        finished      = 1u << 2  ///< a sprite played once reached its end
    };
    d_NEUTRINO_PROMOTE_ENUM(sprite_event);

    /**
     * @brief A sprite playing: the sprite's id and a playhead. A copyable value that owns
     *        nothing, advanced by the game, in its scene's @c fixed_update:
     *
     * @code{.cpp}
     * sprite_instance m_hero{m_walk};                          // a member, made from a sprite member
     *
     * void fixed_update(sim_duration dt, const input_snapshot& in) override {
     *     if (has(m_hero.advance(dt), sprite_event::finished)) { … }
     *     if (jumped) {
     *         m_hero = sprite_instance{m_jump};                // switching is assignment
     *     }
     * }
     * void render() override { draw_sprite(m_pos, m_hero); }  // its current frame
     * @endcode
     *
     * - The leftover time of an advance carries over to the next, and one advance may pass
     *   several frames. A looping sprite never finishes; a sprite played once stays on its last
     *   frame.
     * - A paused scene gets no @c fixed_update, so its instances stand still. A game that does not
     *   advance an instance sees its sprite frozen.
     * - Copies play on their own: two enemies share a starting phase by copying one instance.
     * - Switching is assignment: `hero = sprite_instance{walk}` starts another sprite,
     *   `hero = sprite_instance{walk, hero.elapsed()}` keeps the time, and
     *   `hero = sprite_instance{hero.sprite()}` restarts. A game plays faster or slower by scaling
     *   the dt it passes.
     *
     * The sprite must outlive its instances: advancing or drawing an instance of a sprite that went
     * fails ENFORCE. There is no empty instance; code that has its instance later holds a
     * `std::optional <sprite_instance>`.
     */
    class NEUTRINO_EXPORT sprite_instance {
        public:
            /**
             * @brief An instance of @p sprite, @p start into it.
             *
             * A start past the sprite's duration starts again for a looping sprite (its time in
             * the cycle) and is the end of a sprite played once: its last frame, reported
             * sprite_event::finished by the first advance.
             *
             * @throws std::runtime_error for an unknown sprite, a @p start that is negative or not
             *         finite, or when the application is not ready.
             */
            explicit sprite_instance(sprite_id sprite, sim_duration start = {});

            /**
             * @brief Play @p dt further: the frame shown at the new time, and what happened on
             *        the way, which frame_changed(), looped() and finished() also answer until the
             *        next advance.
             *
             * A sprite played once stops at its end: the advance that reaches it reports
             * sprite_event::finished, and later ones nothing. A still never changes frame, loops
             * or finishes. @p dt of 0 moves no time: it reports only the finish of an instance
             * started at its end, which the first advance reports whatever its @p dt.
             *
             * @throws std::runtime_error when @p dt is negative or not finite, or the sprite went.
             */
            sprite_event advance(sim_duration dt);

            /// @brief The last advance showed another frame than before it.
            [[nodiscard]] bool frame_changed() const noexcept;
            /// @brief The last advance passed the end of a looping sprite.
            [[nodiscard]] bool looped() const noexcept;
            /// @brief The last advance reached the end of a sprite played once.
            [[nodiscard]] bool finished() const noexcept;

            /// @brief The index of the frame shown.
            [[nodiscard]] std::size_t frame() const noexcept;
            /// @brief The time since the current cycle began: below the duration for a looping
            ///        sprite, up to it for a sprite played once; for a still, since the start.
            [[nodiscard]] sim_duration elapsed() const noexcept;
            /// @brief The sprite played.
            [[nodiscard]] sprite_id sprite() const noexcept;
        private:
            sprite_id m_sprite;
            sim_duration m_elapsed;
            std::size_t m_frame;
            sprite_event m_last = sprite_event::none;
            bool m_finish_pending = false; // started at the end of a sprite played once
    };
}
