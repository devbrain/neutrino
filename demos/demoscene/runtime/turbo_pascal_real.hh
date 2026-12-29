#pragma once

#include <cstdint>

namespace demoscene::turbo_pascal {

/**
 * @brief A value of Turbo Pascal's six-byte Real: 40 significant bits, here mantissa / 2^shift.
 *
 * Bas's programs scale pictures through Reals, and where a product lands on a half the last bit
 * decides the pixel; these give what the two kinds of code Borland Pascal compiled give.
 */
struct real {
    std::uint64_t mantissa = 0;
    int shift = 0;
};

/// @p v rounded to the nearest value a Real holds, 40 significant bits, halves away from 0. A
/// double a hair off a half, as a double's sine of π/6 is, comes to the half itself.
[[nodiscard]] double software_real(double v);

/// @p a / @p b as the System unit's software arithmetic gives it ({$N-}): the quotient rounded
/// to the nearest 40 significant bits.
/// @throws std::invalid_argument for a @p b of 0.
[[nodiscard]] real software_quotient(std::uint32_t a, std::uint32_t b);
/// Round(@p i * @p r) as the System unit's software arithmetic gives it: the product rounded to
/// the nearest 40 significant bits, then to an integer, halves away from 0.
[[nodiscard]] std::int64_t software_rounded_product(std::uint16_t i, real r);

/// @p a / @p b worked out on the 80x87 ({$N+}) and stored in a Real: rounded to the nearest 64
/// significant bits, then to the nearest 40, a half up.
/// @throws std::invalid_argument for a @p b of 0.
[[nodiscard]] real fpu_quotient(std::uint32_t a, std::uint32_t b);
/// Round(@p i * @p r) on the 80x87: the product exact in its 64 bits, rounded to an integer with
/// halves to even.
[[nodiscard]] std::int64_t fpu_rounded_product(std::uint16_t i, real r);

} // namespace demoscene::turbo_pascal
