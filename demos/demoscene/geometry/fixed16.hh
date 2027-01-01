#pragma once

#include "../runtime/x86_conversion.hh"

#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace demoscene {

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
/// or for one past the range. X-Sharp's to_fixed() (geometry/xsharp_object.hh) adds 0.5 first.
[[nodiscard]] constexpr fixed16 to_fixed16(float value) noexcept {
    return fixed16::from_bits(x86_int(value * 65536.0f));
}

// 16.16 fixed point as Daniel Vollmer's MATH.ASM and CALC.ASM work it out on the 386, after
// Tigerturtle's (Christian Schmidt's) routines: 1 is 65536, a product keeps bits 16 to 47 of the
// 64-bit product, a quotient rounds toward 0, sums and differences wrap in 32 bits (x86_sum(),
// x86_difference()). BALL and the TEX programs turn their points with it. Michael Abrash's
// X-Sharp (FIXED.ASM) divides the same way, and rounds its products (fixed_multiply_rounded()).

/// A 64-bit quotient as the 386's IDIV gives it: rounded toward 0.
/// @throws std::domain_error where IDIV traps: for @p b 0, or a quotient past 32 bits.
[[nodiscard]] constexpr std::int32_t fixed_quotient(std::int64_t a, std::int32_t b) {
    if (b == 0) {
        throw std::domain_error("fixed16: a division by 0");
    }
    const std::int64_t q = a / b;
    if (q < std::numeric_limits <std::int32_t>::min() || q > std::numeric_limits <std::int32_t>::max()) {
        throw std::domain_error("fixed16: a quotient past 32 bits");
    }
    return static_cast <std::int32_t>(q);
}

/// LMul: bits 16 to 47 of the 64-bit product of @p a and @p b.
[[nodiscard]] constexpr std::int32_t fixed_multiply(std::int32_t a, std::int32_t b) noexcept {
    return static_cast <std::int32_t>(static_cast <std::int64_t>(a) * b >> 16);
}

/// FixedMul in X-Sharp: bits 16 to 47 of the 64-bit product of @p a and @p b with 2^15 added,
/// so rounded to the nearest, halves up.
[[nodiscard]] constexpr std::int32_t fixed_multiply_rounded(std::int32_t a, std::int32_t b) noexcept {
    return static_cast <std::int32_t>((static_cast <std::int64_t>(a) * b + 0x8000) >> 16);
}

/// LQuad: @p a squared, as fixed_multiply().
[[nodiscard]] constexpr std::int32_t fixed_square(std::int32_t a) noexcept {
    return fixed_multiply(a, a);
}

/// LDiv: @p a shifted up 16 bits over @p b, rounded toward 0.
/// @throws as fixed_quotient().
[[nodiscard]] constexpr std::int32_t fixed_divide(std::int32_t a, std::int32_t b) {
    return fixed_quotient(static_cast <std::int64_t>(a) * 65536, b);
}

/// LSqrt: Newton's steps from @p a itself, at most 8, until the quotient is the guess. Each
/// quotient is @p a's 32 bits, unsigned, shifted up 16 over the guess; each new guess the sum of
/// quotient and guess, unsigned, halved.
/// @throws as fixed_quotient(), where a guess comes to 0 or a quotient past 32 bits.
[[nodiscard]] constexpr std::int32_t fixed_sqrt(std::int32_t a) {
    if (a == 0) {
        return 0;
    }
    const auto dividend = static_cast <std::int64_t>(static_cast <std::uint64_t>(static_cast <std::uint32_t>(a)) << 16);
    std::int32_t guess = a;
    for (int steps = 8;;) {
        const std::int32_t quotient = fixed_quotient(dividend, guess);
        if (quotient == guess) {
            return quotient;
        }
        const std::uint32_t sum = static_cast <std::uint32_t>(quotient) + static_cast <std::uint32_t>(guess);
        guess = static_cast <std::int32_t>(sum >> 1);
        if (--steps == 0) {
            return guess;
        }
    }
}

/// A point or a direction in 16.16.
struct fixed_vector {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t z = 0;

    [[nodiscard]] friend constexpr bool operator==(const fixed_vector&, const fixed_vector&) noexcept = default;
};

/// A turn, row by row, in 16.16.
using fixed_matrix = std::array <std::array <std::int32_t, 3>, 3>;

/// An angle's sine and cosine in 16.16, as the programs' tables hold them.
struct fixed_angle {
    std::int32_t sin = 0;
    std::int32_t cos = 0;
};

/**
 * @brief SetMatrix (SetzeMatrix in BALL): the turn by @p a about x, then by @p b about y, then by
 *        @p c about z, Rz(c)·Ry(b)·Rx(a).
 *
 * Each entry is worked out as the programs work it out, every product a fixed_multiply(), the
 * sine of b times the cosine and the sine of c first: (cb·cc, sa·(sb·cc) − ca·sc, ca·(sb·cc) +
 * sa·sc), (cb·sc, sa·(sb·sc) + ca·cc, ca·(sb·sc) − sa·cc), (−sb, sa·cb, ca·cb).
 */
[[nodiscard]] constexpr fixed_matrix fixed_turn(fixed_angle a, fixed_angle b, fixed_angle c) noexcept {
    const std::int32_t sbcc = fixed_multiply(b.sin, c.cos);
    const std::int32_t sbsc = fixed_multiply(b.sin, c.sin);
    return {{{fixed_multiply(b.cos, c.cos), x86_difference(fixed_multiply(a.sin, sbcc), fixed_multiply(a.cos, c.sin)),
              x86_sum(fixed_multiply(a.cos, sbcc), fixed_multiply(a.sin, c.sin))},
             {fixed_multiply(b.cos, c.sin), x86_sum(fixed_multiply(a.sin, sbsc), fixed_multiply(a.cos, c.cos)),
              x86_difference(fixed_multiply(a.cos, sbsc), fixed_multiply(a.sin, c.cos))},
             {x86_difference(0, b.sin), fixed_multiply(a.sin, b.cos), fixed_multiply(a.cos, b.cos)}}};
}

/// RotierePunkte for one point: @p p turned by @p m, each row's three products fixed_multiply()'s,
/// summed.
[[nodiscard]] constexpr fixed_vector fixed_rotate(const fixed_matrix& m, const fixed_vector& p) noexcept {
    const auto row = [&p](const std::array <std::int32_t, 3>& r) {
        return x86_sum(x86_sum(fixed_multiply(p.x, r[0]), fixed_multiply(p.y, r[1])), fixed_multiply(p.z, r[2]));
    };
    return {row(m[0]), row(m[1]), row(m[2])};
}

} // namespace demoscene
