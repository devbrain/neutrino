//
// Created by igor on 16/12/2026.
//

#pragma once

/**
 * @file builtin_transitions.hh
 * @brief The built-in transitions: melt, crossfade, fade_through, wipe and slide (painter.md
 *        §2.19, render_model.md R61).
 *
 * Each is a struct of fields, written with designated initialisers and given to a stack call
 * (scene_stack.hh):
 * @code
 * replace_scene(std::make_unique<play_scene>(), melt{.seed = 7});
 * push_scene(std::make_unique<map_scene>(), slide{.direction = transition_direction::left});
 * pop_scene(crossfade{.duration = sim_duration{0.3f}});
 * @endcode
 * Given, it becomes a @ref transition that holds its running state: the fields are checked
 * then (ENFORCE), once. A game's own transition can hold one and draw through it:
 * @code
 * transition inner = crossfade{};
 * @endcode
 *
 * The timed ones are linear in time: the progress is the time since the change over the
 * duration, at most 1, summed from the fixed steps. They end at the step nearest the
 * duration: the first update after which less than half a step remains. A duration of 0
 * ends at the first update, and a frame drawn before it shows the end, the new scene alone.
 * They draw the old picture with transition_frame::draw_old(), on the window's pixel grid
 * and within the render area.
 */

#include <cstdint>

#include <neutrino/neutrino_export.h>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/transition.hh>
#include <neutrino/video/color.hh>

namespace neutrino {
    /// @brief Where a wipe's edge or a slide's old picture moves.
    enum class transition_direction : std::uint8_t {
        left,
        right,
        up,
        down
    };

    /**
     * @brief Doom's melt: the old picture in columns that fall after random delays, uncovering
     *        the new scene.
     *
     * Each column waits 0 to 15 ticks: the first a random number of them, each next one its
     * neighbour's delay, the same, one more or one fewer, kept within 0 to 15. Then it falls
     * with Doom's acceleration: 1, 2, 4, 8 and 16 rows in its first ticks, 8 rows a tick
     * after; what falls out of the render area is not drawn. A row is 1/200 of the render
     * area's height and a tick 1/35 s at speed 1, so a melt takes the same time at any size:
     * at most 1.2 s at speed 1. Between ticks a column moves linearly, so it moves at every
     * fixed step. The same seed falls the same way, on every platform. It ends at the first
     * update after which every column has fallen out of the render area.
     */
    struct NEUTRINO_EXPORT melt {
        /// Columns of equal width across the render area: 1 to 4096. 160 is Doom's, 2 pixels
        /// wide at 320.
        int columns = 160;
        /// How fast it runs: 1 is Doom's; 2 twice as fast. Finite, above 0.
        float speed = 1.0f;
        /// Chooses the delays: the same seed falls the same way.
        std::uint64_t seed = 0;

        /// @brief The running melt. ENFORCE: the fields are as documented.
        operator transition() const; // NOLINT(google-explicit-constructor): a stack call takes one as written
    };

    /// @brief The old picture fades out over the new scene.
    struct NEUTRINO_EXPORT crossfade {
        /// How long it takes. Finite, not below 0.
        sim_duration duration{0.5f};

        /// @brief The running crossfade. ENFORCE: the duration is as documented.
        operator transition() const; // NOLINT(google-explicit-constructor): a stack call takes one as written
    };

    /// @brief The old picture fades to the colour in the first half of the duration; the
    ///        colour fades to the new scene in the second.
    struct NEUTRINO_EXPORT fade_through {
        /// How long it takes, both halves. Finite, not below 0.
        sim_duration duration{1.0f};
        /// The colour between the scenes: opaque.
        neutrino::color color = colors::black;

        /// @brief The running fade. ENFORCE: the fields are as documented.
        operator transition() const; // NOLINT(google-explicit-constructor): a stack call takes one as written
    };

    /// @brief An edge moving in the direction across the render area uncovers the new scene;
    ///        the old picture stays still.
    struct NEUTRINO_EXPORT wipe {
        /// How long it takes. Finite, not below 0.
        sim_duration duration{0.5f};
        /// Where the edge moves: @c left starts at the right side and uncovers the new scene
        /// behind the edge as it goes.
        transition_direction direction = transition_direction::left;

        /// @brief The running wipe. ENFORCE: the fields are as documented.
        operator transition() const; // NOLINT(google-explicit-constructor): a stack call takes one as written
    };

    /// @brief The whole old picture slides out in the direction, moved by whole pixels,
    ///        uncovering the new scene.
    struct NEUTRINO_EXPORT slide {
        /// How long it takes. Finite, not below 0.
        sim_duration duration{0.5f};
        /// Where the old picture moves.
        transition_direction direction = transition_direction::left;

        /// @brief The running slide. ENFORCE: the fields are as documented.
        operator transition() const; // NOLINT(google-explicit-constructor): a stack call takes one as written
    };
}
