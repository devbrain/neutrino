#pragma once

#include <limits>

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

/// @p a + @p b in 32 bits, wrapping past an int's range as x86's adds do, where C leaves the
/// overflow undefined.
[[nodiscard]] constexpr int x86_sum(int a, int b) noexcept {
    return static_cast <int>(static_cast <unsigned>(a) + static_cast <unsigned>(b));
}

/// @p a - @p b in 32 bits, wrapping as x86's subtractions do.
[[nodiscard]] constexpr int x86_difference(int a, int b) noexcept {
    return static_cast <int>(static_cast <unsigned>(a) - static_cast <unsigned>(b));
}

/// @p a · @p b in 32 bits, wrapping as x86's multiplications do.
[[nodiscard]] constexpr int x86_product(int a, int b) noexcept {
    return static_cast <int>(static_cast <unsigned>(a) * static_cast <unsigned>(b));
}

} // namespace demoscene
