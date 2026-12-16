//
// Created by igor on 16/12/2026.
//

#pragma once

#include <cstdint>
#include <vector>

// The built-in transitions' arithmetic (painter.md §2.19, builtin_transitions.hh), apart from
// their drawing, so the tests can check it.

namespace neutrino::detail {
    /// Doom's ticks a second: a melt's at speed 1.
    inline constexpr double melt_ticks_per_second = 35.0;
    /// Doom's screen height in rows: a melt's row is this part of the render area's height.
    inline constexpr double melt_rows = 200.0;
    /// The longest delay of a melt's column, in ticks.
    inline constexpr int melt_longest_delay = 15;

    /**
     * @brief The delays of @p columns melt columns, in ticks, chosen by @p seed: the first 0
     *        to 15, each next one its neighbour's, the same, one more or one fewer, kept within
     *        0 to 15. The same on every platform: euler's PCG32, no standard distribution.
     */
    [[nodiscard]] std::vector <int> melt_delays(std::uint64_t seed, int columns);

    /**
     * @brief The rows a melt's column has fallen @p ticks after its delay: Doom's at whole
     *        ticks (0, 1, 3, 7, 15, 31, then 8 more a tick), linear between; 0 before.
     */
    [[nodiscard]] double melt_fallen(double ticks) noexcept;

    /**
     * @brief A timed transition's progress: @p elapsed over @p duration, at most 1; 1 for a
     *        duration of 0, which shows the end.
     */
    [[nodiscard]] double transition_progress(double elapsed, double duration) noexcept;

    /**
     * @brief Whether a timed transition ends at the update that brought it to @p elapsed with
     *        a step of @p step: at the step nearest @p duration, the first after which less
     *        than half a step remains. A duration of 0 ends at the first update.
     */
    [[nodiscard]] bool transition_ended(double elapsed, double step, double duration) noexcept;

    /// @brief An alpha for @p amount of 0 to 1: 255 × @p amount, rounded.
    [[nodiscard]] std::uint8_t alpha_of(double amount) noexcept;
}
