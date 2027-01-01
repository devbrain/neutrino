#pragma once

#include <euler/math/basic.hh>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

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

/// The 16-bit word at @p at of @p bytes, its low byte first as x86 stores it: a file's Word.
[[nodiscard]] constexpr std::uint16_t word_at(std::span <const std::uint8_t> bytes, std::size_t at) {
    return static_cast <std::uint16_t>(bytes[at] | (bytes[at + 1] << 8));
}

/// word_at() read as a signed 16-bit number: a file's Integer.
[[nodiscard]] constexpr std::int16_t signed_word_at(std::span <const std::uint8_t> bytes, std::size_t at) {
    return static_cast <std::int16_t>(word_at(bytes, at));
}

} // namespace demoscene
