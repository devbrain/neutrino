#pragma once

#include <array>
#include <cstdint>

namespace demoscene {

/**
 * @brief The random numbers of Johan Gardhage's RETRO library, from the generator his programs
 *        get on Linux: RAND is <tt>(float) rand() / RAND_MAX</tt>, RANDOM(n) its integer part
 *        times n.
 *
 * This is glibc's rand() -- an additive feedback over 31 words, the first 310 of its numbers
 * thrown away -- from seed 1, its default. The library seeds it with the time, so each run of a
 * program starts differently; a port starts the same every run. RAND can be 1: the largest
 * numbers round up to RAND_MAX as floats.
 */
class retro_random {
public:
    retro_random() noexcept {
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

    /// glibc's rand(): 0 to 2^31 - 1.
    [[nodiscard]] int rand() noexcept {
        const std::size_t front = (m_rear + 28) % 31;      // the word 3 places behind the newest
        m_r[m_rear] = static_cast <std::int32_t>(static_cast <std::uint32_t>(m_r[m_rear]) +
                                                 static_cast <std::uint32_t>(m_r[front]));
        const auto result = static_cast <int>(static_cast <std::uint32_t>(m_r[m_rear]) >> 1);
        m_rear = (m_rear + 1) % 31;
        return result;
    }
    /// RAND: 0 to 1.
    [[nodiscard]] float unit() noexcept {
        return static_cast <float>(rand()) / static_cast <float>(2147483647);
    }
    /// RANDOM(n): <tt>(int) (RAND * n)</tt>, 0 to n, n only when RAND is 1.
    [[nodiscard]] int below(int n) noexcept {
        return static_cast <int>(unit() * static_cast <float>(n));
    }
    /// RANDOMF(n): <tt>(float) (RAND * n)</tt>.
    [[nodiscard]] float below(float n) noexcept {
        return unit() * n;
    }

private:
    std::array <std::int32_t, 31> m_r{};
    std::size_t m_rear = 3;                 // the word the next number replaces: glibc starts at 3
};

} // namespace demoscene
