#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace demoscene {

/**
 * @brief The C library's rand() of glibc, as the programs built on Linux got it: an additive
 *        feedback over 31 words, the first 310 of its numbers thrown away, from seed 1, its
 *        default.
 *
 * RETRO's programs seed it with the time, so each run of one starts differently; a port starts
 * the same every run. oldskewlish's samples never seed it.
 */
class glibc_random {
public:
    /// RAND_MAX: the largest number rand() gives, 2^31 - 1.
    static constexpr int max = 2147483647;

    glibc_random() noexcept {
        m_r[0] = 1;
        for (std::size_t i = 1; i < 31; ++i) {
            // 16807 * r mod (2^31 - 1), as glibc's srandom_r computes it
            const std::int64_t hi = m_r[i - 1] / 127773;
            const std::int64_t lo = m_r[i - 1] % 127773;
            std::int64_t word = 16807 * lo - 2836 * hi;
            if (word < 0) {
                word += 2147483647;
            }
            m_r[i] = static_cast <std::int32_t>(word);
        }
        for (int i = 0; i < 310; ++i) {
            static_cast <void>(rand());
        }
    }

    /// glibc's rand(): 0 to max.
    [[nodiscard]] int rand() noexcept {
        const std::size_t front = (m_rear + 28) % 31;      // the word 3 places behind the newest
        m_r[m_rear] = static_cast <std::int32_t>(static_cast <std::uint32_t>(m_r[m_rear]) +
                                                 static_cast <std::uint32_t>(m_r[front]));
        const auto result = static_cast <int>(static_cast <std::uint32_t>(m_r[m_rear]) >> 1);
        m_rear = (m_rear + 1) % 31;
        return result;
    }

private:
    std::array <std::int32_t, 31> m_r{};
    std::size_t m_rear = 3;                 // the word the next number replaces: glibc starts at 3
};

/// RETRO's RAND: <tt>(float) rand() / RAND_MAX</tt>, 0 to 1. It can be 1: the largest numbers
/// round up to RAND_MAX as floats.
[[nodiscard]] inline float random_unit(glibc_random& g) noexcept {
    return static_cast <float>(g.rand()) / static_cast <float>(glibc_random::max);
}
/// RETRO's RANDOM(n): <tt>(int) (RAND * n)</tt>, 0 to n, n only when RAND is 1.
[[nodiscard]] inline int random_scaled(glibc_random& g, int n) noexcept {
    return static_cast <int>(random_unit(g) * static_cast <float>(n));
}
/// C's <tt>rand() % n</tt>: 0 to n - 1.
[[nodiscard]] inline int random_below(glibc_random& g, int n) noexcept {
    return g.rand() % n;
}
/// RETRO's RANDOMF(n): <tt>(float) (RAND * n)</tt>.
[[nodiscard]] inline float random_scaled(glibc_random& g, float n) noexcept {
    return random_unit(g) * n;
}

/// oldskewlish's GetIntRandomValue: min + rand() / (RAND_MAX / (max - min + 1)), in ints.
[[nodiscard]] inline int random_between(glibc_random& g, int min, int max) noexcept {
    return min + g.rand() / (glibc_random::max / (max - min + 1));
}
/// oldskewlish's GetFloatRandomValue: min + rand() / RAND_MAX · (max - min), in floats.
[[nodiscard]] inline float random_between(glibc_random& g, float min, float max) noexcept {
    return min + random_unit(g) * (max - min);
}

} // namespace demoscene
