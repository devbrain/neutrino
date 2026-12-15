//
// Created by igor on 15/12/2026.
//

#pragma once

/**
 * @file mesh_effects.hh
 * @brief The built-in mesh effects (painter.md §2.18, render_model.md R60): waves, skews,
 *        perspective, pinch and punch, a turn in 3-D.
 *
 * Each is a value with named fields and an operator() taking the whole grid, so it is a
 * mesh_effect. A scene keeps its effects as members, changes their fields in fixed_update()
 * (the moving ones through advance()) and draws them in render():
 *
 * @code
 * wave_horizontal m_wave{.amplitude = 3, .frequency = 1.5f, .speed = 1};
 * void fixed_update(sim_duration dt, const input_snapshot&) override { m_wave.advance(dt); }
 * void render() override { draw_mesh(flag_rect, m_flag, {m_wave}, {.grid = {2, 24}}); }
 * @endcode
 *
 * Distances are render pixels, angles degrees, and an anchor is measured on the shape's box as
 * the effects before left it (mesh_grid::bounds()): a fraction of its width and height, or
 * anchor::pixel() render pixels from its top-left corner. A default-made effect changes
 * nothing. Each effect fails (ENFORCE) on a field it cannot draw with, when it runs, and
 * advance() on a speed or a step that is not finite.
 */

#include <neutrino/video/painter/draw_mesh.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/neutrino_export.h>

#include <chrono>

namespace neutrino {
    /// @brief Moves each row sideways along a sine: a flag in the wind, a heat haze.
    struct NEUTRINO_EXPORT wave_horizontal {
        float amplitude{0.0f}; ///< how far a row moves at most, in render pixels
        float frequency{1.0f}; ///< waves from the top row to the bottom row
        float phase{0.0f};     ///< where the wave starts, in waves: 0.5 is half a wave
        float speed{0.0f};     ///< waves a second that advance() moves the phase by

        /// @brief Moves the phase by @c speed × @p dt, kept within 0..1.
        /// @throws when @c speed or @p dt is not finite.
        void advance(std::chrono::duration <float> dt);
        /// @throws when @c amplitude, @c frequency or @c phase is not finite.
        void operator()(mesh_grid& grid) const;
    };

    /// @brief Moves each column up and down along a sine: a wave running across.
    struct NEUTRINO_EXPORT wave_vertical {
        float amplitude{0.0f}; ///< how far a column moves at most, in render pixels
        float frequency{1.0f}; ///< waves from the left column to the right column
        float phase{0.0f};     ///< where the wave starts, in waves: 0.5 is half a wave
        float speed{0.0f};     ///< waves a second that advance() moves the phase by

        /// @brief Moves the phase by @c speed × @p dt, kept within 0..1.
        /// @throws when @c speed or @p dt is not finite.
        void advance(std::chrono::duration <float> dt);
        /// @throws when @c amplitude, @c frequency or @c phase is not finite.
        void operator()(mesh_grid& grid) const;
    };

    /// @brief Slants the shape about its middle: its vertical edges turn by @c angle, clockwise
    ///        as rotations are -- the top moves right, the bottom left.
    struct NEUTRINO_EXPORT skew_horizontal {
        float angle{0.0f}; ///< degrees, between -90 and 90

        /// @throws when @c angle is not finite or not between -90 and 90.
        void operator()(mesh_grid& grid) const;
    };

    /// @brief Slants the shape about its middle: its horizontal edges turn by @c angle, clockwise
    ///        as rotations are -- the right side moves down, the left up.
    struct NEUTRINO_EXPORT skew_vertical {
        float angle{0.0f}; ///< degrees, between -90 and 90

        /// @throws when @c angle is not finite or not between -90 and 90.
        void operator()(mesh_grid& grid) const;
    };

    /// @brief Narrows the rows from top to bottom: each row's corners move across, towards the
    ///        row's middle or away from it. A trapezoid, a road running away.
    struct NEUTRINO_EXPORT perspective {
        float top{1.0f};    ///< the top row's width, as a fraction of what it was
        float bottom{1.0f}; ///< the bottom row's width, as a fraction of what it was

        /// @throws when a field is not finite.
        void operator()(mesh_grid& grid) const;
    };

    /// @brief Pushes the corners near @c centre away from it (a bulge, @c amount above 0) or
    ///        pulls them towards it (a pinch, below 0), most at the centre and not at all at
    ///        @c radius.
    struct NEUTRINO_EXPORT pinch_punch {
        anchor centre{anchor::centre}; ///< on the shape's box
        float radius{0.5f};            ///< as a fraction of the box's width and height; 0 changes nothing
        float amount{0.0f};            ///< 1 moves a corner next to the centre twice as far out

        /// @throws when a field is not finite or @c radius is negative.
        void operator()(mesh_grid& grid) const;
    };

    /**
     * @brief Turns the shape in 3-D about @c pivot and projects it: a card flip, a board tilting
     *        away.
     *
     * The shape turns by @c roll in its plane (clockwise, as rotations are), then by @c yaw about
     * its vertical axis (above 0 the right side goes away), then by @c pitch about its
     * horizontal axis (above 0 the top goes away). Past 90° it shows its back, mirrored. Seen
     * from @c perspective times the shape's larger side away, the far parts come out smaller.
     */
    struct NEUTRINO_EXPORT rotate_3d {
        float pitch{0.0f};             ///< degrees about the horizontal axis
        float yaw{0.0f};               ///< degrees about the vertical axis
        float roll{0.0f};              ///< degrees in the plane, clockwise
        float pitch_speed{0.0f};       ///< degrees a second that advance() adds to @c pitch
        float yaw_speed{0.0f};         ///< degrees a second that advance() adds to @c yaw
        float roll_speed{0.0f};        ///< degrees a second that advance() adds to @c roll
        anchor pivot{anchor::centre};  ///< on the shape's box
        float perspective{2.0f};       ///< the eye's distance in the shape's larger side; 0: none
        float shade{0.0f};             ///< 0..1: how dark a corner half the larger side away, or further, gets

        /// @brief Adds each speed × @p dt to its angle, kept within 0..360.
        /// @throws when a speed or @p dt is not finite.
        void advance(std::chrono::duration <float> dt);
        /// @throws when an angle, @c pivot or @c perspective is not finite, @c perspective is
        ///         negative or @c shade is not within 0..1.
        void operator()(mesh_grid& grid) const;
    };
}
