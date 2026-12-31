#pragma once

// What Turbo Pascal's System unit and DOS gave a program: its random numbers and the time of day.

#include <cstdint>

namespace demoscene::turbo_pascal {

/// System's random numbers: RandSeed, and the step of its linear congruential generator that
/// Random takes.
class random_generator {
public:
    /// RandSeed stepped to RandSeed·134775813 + 1, as each of Random's numbers steps it: the new
    /// RandSeed, for a program's own numbers from System's seed.
    [[nodiscard]] std::uint32_t next_seed() noexcept {
        m_seed = m_seed * 134775813u + 1u;
        return m_seed;
    }
    /// Random(range): next_seed(), then 0 to @p range - 1 from its top bits, RandSeed·range div
    /// 2^32; 0 for a @p range of 0.
    [[nodiscard]] int random(std::uint16_t range) noexcept {
        return static_cast <int>(static_cast <std::uint64_t>(next_seed()) * range >> 32);
    }
    /// Random with no range, a Real from 0 to below 1, as BP7 gave it with {$N+}: next_seed() read
    /// as a signed 32-bit number, over 2^32, plus 1/2.
    [[nodiscard]] double random() noexcept {
        return static_cast <std::int32_t>(next_seed()) / 4294967296.0 + 0.5;
    }
    /// RandSeed set, as Randomize or a program sets it.
    void set_seed(std::uint32_t seed) noexcept { m_seed = seed; }

private:
    std::uint32_t m_seed = 0;
};

/// The time of day as DOS's function 2Ch gives it.
struct time_of_day {
    int hour = 0;
    int minute = 0;
    int second = 0;
    int hundredths = 0;

    friend constexpr bool operator==(const time_of_day&, const time_of_day&) noexcept = default;
};

/// The time of day @p retraces VGA retraces, 70 a second, after 12:00:00.00: the hundredths
/// truncated, the hour wrapping at 24.
[[nodiscard]] time_of_day time_of_day_after(std::uint64_t retraces) noexcept;

/// Randomize's seed from @p t: its hour and minute the low word, as DOS returns them in CX, and
/// its second and hundredths the high one, as in DX.
[[nodiscard]] std::uint32_t randomize_seed(const time_of_day& t) noexcept;

} // namespace demoscene::turbo_pascal
