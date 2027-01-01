#pragma once

#include <euler/math/basic.hh>

#include <cstdint>
#include <limits>
#include <stdexcept>

namespace demoscene {

/**
 * @brief A number truncated to an int as the x86's conversion instructions truncate it: towards
 *        0, and the lowest int for no number or for one past the int's range.
 *
 * C and C++ leave the conversion of a number out of an int's range undefined; the programs the
 * gallery ports were built for x86, where the conversion gives -2147483648, and the ports give
 * what they gave. A float converts as its double does.
 */
[[nodiscard]] constexpr int x86_int(double value) noexcept {
    constexpr double limit = 2147483648.0;
    return value >= -limit && value < limit ? static_cast <int>(value) : std::numeric_limits <int>::min();
}

/**
 * @brief A number converted to an unsigned as x86-64 converts a double to one: truncated
 *        towards 0 to 64 bits, of which the low 32 are kept; 0 for no number or for one past
 *        64 bits.
 *
 * C and C++ leave the conversion undefined where the truncated number is negative or past an
 * unsigned's range; the programs counted frames down past 0 and turned angles below 0, and
 * x86-64 wraps them round 2^32.
 */
[[nodiscard]] constexpr unsigned x86_unsigned(double value) noexcept {
    constexpr double limit = 9223372036854775808.0;
    return value >= -limit && value < limit ? static_cast <unsigned>(static_cast <long long>(value)) : 0u;
}

/// RETRO's CLAMP, CLAMP128 and CLAMP256: @p value held to @p low .. @p high, both included, and
/// truncated as x86 truncates; no number is the lowest int. As in RETRO, a value below @p low
/// is @p low before a value above @p high is @p high, so with @p low past @p high the result
/// is @p low below it and @p high otherwise.
[[nodiscard]] inline int x86_clamp(double value, int low, int high) noexcept {
    return x86_int(euler::clamp(value, static_cast <double>(low), static_cast <double>(high)));
}

/// @p a + @p b in 32 bits, wrapping past an int's range as x86's adds do, where C leaves the
/// overflow undefined.
[[nodiscard]] constexpr int x86_sum(int a, int b) noexcept {
    return static_cast <int>(static_cast <unsigned>(a) + static_cast <unsigned>(b));
}

/// @p a - @p b in 32 bits, wrapping as x86's subtractions do.
[[nodiscard]] constexpr int x86_difference(int a, int b) noexcept {
    return static_cast <int>(static_cast <unsigned>(a) - static_cast <unsigned>(b));
}

/// @p a - @p b in 16 bits, wrapping as a 16-bit program's int subtractions do, then widened.
[[nodiscard]] constexpr int x86_difference16(int a, int b) noexcept {
    const auto wrapped = static_cast <std::uint16_t>(static_cast <unsigned>(a) - static_cast <unsigned>(b));
    return static_cast <std::int16_t>(wrapped);
}

/// @p a · @p b in 32 bits, wrapping as x86's multiplications do.
[[nodiscard]] constexpr int x86_product(int a, int b) noexcept {
    return static_cast <int>(static_cast <unsigned>(a) * static_cast <unsigned>(b));
}

/**
 * @brief A 16.16 fixed-point number in 32 bits, as the programs keep their positions, steps and
 *        colours: its sums, differences and products wrap as x86's do, where C leaves an int's
 *        overflow undefined.
 */
class fixed16 {
public:
    constexpr fixed16() noexcept = default;

    /// The number whose 32 bits are @p bits: @p bits / 65536.
    [[nodiscard]] static constexpr fixed16 from_bits(std::int32_t bits) noexcept { return fixed16(bits); }
    /// @p whole, its bits past the 16th dropped as x86's shift drops them.
    [[nodiscard]] static constexpr fixed16 of(int whole) noexcept {
        return fixed16(static_cast <std::int32_t>(static_cast <std::uint32_t>(whole) << 16));
    }

    [[nodiscard]] constexpr std::int32_t bits() const noexcept { return m_bits; }
    /// The whole part, rounded down, as a shift right by 16 gives it.
    [[nodiscard]] constexpr int floor() const noexcept { return m_bits >> 16; }
    /// The whole part, truncated towards 0, as a division by 65536 gives it.
    [[nodiscard]] constexpr int truncated() const noexcept { return m_bits / 65536; }

    [[nodiscard]] friend constexpr fixed16 operator+(fixed16 a, fixed16 b) noexcept {
        return fixed16(x86_sum(a.m_bits, b.m_bits));
    }
    [[nodiscard]] friend constexpr fixed16 operator-(fixed16 a, fixed16 b) noexcept {
        return fixed16(x86_difference(a.m_bits, b.m_bits));
    }
    [[nodiscard]] friend constexpr fixed16 operator*(fixed16 a, int n) noexcept {
        return fixed16(x86_product(a.m_bits, n));
    }
    /// @p a over @p n, truncated towards 0 as x86's division truncates.
    /// @throws std::domain_error for @p n 0, and for the lowest number over -1, where x86's
    ///         division traps.
    [[nodiscard]] friend constexpr fixed16 operator/(fixed16 a, int n) {
        if (n == 0 || (n == -1 && a.m_bits == std::numeric_limits <std::int32_t>::min())) {
            throw std::domain_error("fixed16: a division x86 traps on");
        }
        return fixed16(a.m_bits / n);
    }
    constexpr fixed16& operator+=(fixed16 d) noexcept { return *this = *this + d; }
    [[nodiscard]] friend constexpr bool operator==(fixed16, fixed16) noexcept = default;

private:
    explicit constexpr fixed16(std::int32_t bits) noexcept : m_bits(bits) {}

    std::int32_t m_bits = 0;
};

/// FloatToFP16: @p value in 16.16, truncated as x86 truncates; the lowest number for no number
/// or for one past the range.
[[nodiscard]] constexpr fixed16 float_to_fp16(float value) noexcept {
    return fixed16::from_bits(x86_int(value * 65536.0f));
}

} // namespace demoscene
