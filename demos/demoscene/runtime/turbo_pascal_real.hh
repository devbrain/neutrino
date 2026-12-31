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

/// @p a + @p b, two Reals, as the software arithmetic adds them: the one of the lesser exponent
/// shifted into a window of 48 bits, the bits shifted past it dropped, the sum rounded to 40
/// significant bits, halves up; one more than 40 places below the other is dropped whole. A
/// difference is a sum with the second Real negated.
/// @throws std::invalid_argument unless @p a and @p b are Reals: 0, or 40 significant bits at
///         most between 2^-128 and 2^127 in size. std::overflow_error for a sum of 2^127 or more;
///         one under 2^-128 is 0.
[[nodiscard]] double software_sum(double a, double b);
/// @p a · @p b, two Reals, as the software arithmetic multiplies them: the top 48 bits of the
/// product of their 40-bit mantissas, a 0 shifted in when its top bit is clear, rounded to 40
/// significant bits, halves up.
/// @throws as software_sum().
[[nodiscard]] double software_product(double a, double b);
/// @p a / @p b, two Reals, as the software arithmetic divides them: the quotient rounded to 40
/// significant bits by the first bit past them, as software_quotient() rounds.
/// @throws as software_sum(), and std::invalid_argument for a @p b of 0.
[[nodiscard]] double software_ratio(double a, double b);
/// Sin(@p x), a Real, as the System unit works it out: x as it is under 2^-21; else brought
/// under 2π, a Real's 2π, then under π/2 by its sum or difference with a Real's π, and multiplied
/// by a series in x² of seven terms, each step a Real rounded as the operations above round.
/// Its sine of 150°, 5π/6 as a Real, is a half, where a double's is a hair under.
/// @throws as software_sum().
[[nodiscard]] double software_sin(double x);
/// Cos(@p x), a Real, as the System unit works it out: Sin(−(x − π/2)), the sum a Real's.
/// @throws as software_sum().
[[nodiscard]] double software_cos(double x);

/// @p a / @p b worked out on the 80x87 ({$N+}) and stored in a Real: rounded to the nearest 64
/// significant bits, then to the nearest 40, a half up.
/// @throws std::invalid_argument for a @p b of 0.
[[nodiscard]] real fpu_quotient(std::uint32_t a, std::uint32_t b);
/// Round(@p i * @p r) on the 80x87: the product exact in its 64 bits, rounded to an integer with
/// halves to even.
[[nodiscard]] std::int64_t fpu_rounded_product(std::uint16_t i, real r);

} // namespace demoscene::turbo_pascal
