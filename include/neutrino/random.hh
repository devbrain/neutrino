//
// Created by igor on 20/12/2026.
//

#pragma once

/**
 * @file random.hh
 * @brief Random numbers: a seedable random_generator, and quick free functions in
 *        neutrino::random on a generator of the calling thread.
 *
 * The same seed gives the same sequence on every platform and compiler, so a run can be
 * replayed from its seed: `random_generator dice{42};` then `dice.between(1, 6)`. That holds
 * bit for bit for between(), unit() and chance(); normal() goes through the platform's
 * math library, whose last bits differ between platforms, so branch on it with care in a
 * replayed run. Integer ranges include both ends (a die is 1..6); float ranges are
 * [min, max).
 *
 * A Simplex program or a scene that just wants a number calls the free functions:
 * `random::between(0, 319)`, `random::chance(0.25f)`. random::seed(42) makes the calling
 * thread's functions give `random_generator{42}`'s sequence.
 */

#include <cstdint>
#include <memory>
#include <neutrino/neutrino_export.h>

namespace neutrino {
    /**
     * @brief A seedable source of random numbers. Each system or effect that wants its own
     *        reproducible sequence owns one (an enemy's moves, a level's particles).
     *
     * Not thread-safe: one per thread. A copy continues the same sequence as the original; a
     * moved-from generator may only be assigned to or destroyed. Arguments outside a call's
     * rules fail (ENFORCE).
     */
    class NEUTRINO_EXPORT random_generator {
        public:
            /// Seeded from the system's entropy source: a different sequence every run.
            random_generator();
            /// The sequence of @p seed.
            explicit random_generator(std::uint64_t seed);

            random_generator(const random_generator& other);
            random_generator& operator =(const random_generator& other);
            random_generator(random_generator&& other) noexcept;
            random_generator& operator =(random_generator&& other) noexcept;
            ~random_generator();

            /// Start the sequence of @p seed again.
            void seed(std::uint64_t seed);

            /// An int in [min, max], both ends included: between(1, 6) throws a die.
            /// Requires min <= max.
            [[nodiscard]] int between(int min, int max);
            /// A float in [min, max); min when they are equal. Requires finite min <= max
            /// whose difference is finite.
            [[nodiscard]] float between(float min, float max);
            /// A float in [0, 1).
            [[nodiscard]] float unit();
            /// True with probability @p p: chance(0.25f) is true one time in four, chance(0)
            /// never, chance(1) always. Requires 0 <= p <= 1. Resolution 2^-32: a p below
            /// that is true one time in 2^32.
            [[nodiscard]] bool chance(float p);
            /// Normally distributed around @p mean: about two thirds of the values fall within
            /// @p stddev of it, none further than 8 stddev. Requires a finite stddev >= 0 (0
            /// gives the mean) and |mean| + 8 stddev finite, so every value is finite. Not bit
            /// for bit the same on every platform (see the file comment).
            [[nodiscard]] float normal(float mean, float stddev);

        private:
            struct impl;
            std::unique_ptr <impl> m_pimpl;
    };

    /// Quick random numbers from the calling thread's generator, seeded from the system's
    /// entropy source when the thread first uses it. The rules are random_generator's.
    namespace random {
        /// An int in [min, max], both ends included.
        [[nodiscard]] NEUTRINO_EXPORT int between(int min, int max);
        /// A float in [min, max); min when they are equal.
        [[nodiscard]] NEUTRINO_EXPORT float between(float min, float max);
        /// A float in [0, 1).
        [[nodiscard]] NEUTRINO_EXPORT float unit();
        /// True with probability @p p.
        [[nodiscard]] NEUTRINO_EXPORT bool chance(float p);
        /// Normally distributed around @p mean, spread @p stddev.
        [[nodiscard]] NEUTRINO_EXPORT float normal(float mean, float stddev);
        /// Restart the calling thread's sequence from @p seed: what follows is
        /// `random_generator{seed}`'s sequence. Other threads keep theirs.
        NEUTRINO_EXPORT void seed(std::uint64_t seed);
    }
}
