//
// Created by igor on 18/12/2026.
//

#pragma once

/**
 * @file durations.hh
 * @brief The engine's two time types: @ref neutrino::sim_duration "sim_duration", the simulation's,
 *        and @ref neutrino::frame_duration "frame_duration", the wall clock's per frame.
 */

#include <chrono>

namespace neutrino {
    /// @brief Floating-point milliseconds. Wall-clock frame delta for render-rate cosmetics; the
    /// simulation itself runs on @ref sim_duration, not this.
    using frame_duration = std::chrono::duration <float, std::milli>;

    /// @brief The one simulation-time duration, seconds-based. Physics speaks this end to end; it is
    /// the fixed tick handed to @ref base_scene::fixed_update, and what a sprite's frames last.
    using sim_duration = std::chrono::duration <float>;
}
