#include "turbo_pascal_real.hh"

#include <bit>
#include <cmath>
#include <stdexcept>
#include <cstdint>

namespace demoscene::turbo_pascal {

namespace {

/// @p a / @p b to @p bits significant bits, cut off: quotient / 2^shift, and what remains of the
/// dividend, below @p b.
struct long_division {
    std::uint64_t quotient;
    int shift;
    std::uint64_t remainder;
};

void check_divisor(std::uint32_t b) {
    if (b == 0) {
        throw std::invalid_argument("turbo_pascal: a division by 0");
    }
}

long_division divide(std::uint32_t a, std::uint32_t b, int bits) {
    check_divisor(b);
    long_division d{a / b, 0, a % b};
    while (d.quotient < (std::uint64_t{1} << (bits - 1))) {
        d.remainder <<= 1;
        d.quotient <<= 1;
        if (d.remainder >= b) {
            d.remainder -= b;
            d.quotient |= 1;
        }
        ++d.shift;
    }
    return d;
}

/// @p value rounded to an integer after dropping its low @p shift bits: halves up when
/// @p halves_to_even is false, to the even neighbour when it is true.
std::uint64_t round_off(std::uint64_t value, int shift, bool halves_to_even) {
    if (shift <= 0) {
        return value;
    }
    const std::uint64_t kept = value >> shift;
    const std::uint64_t dropped = value & ((std::uint64_t{1} << shift) - 1);
    const std::uint64_t half = std::uint64_t{1} << (shift - 1);
    if (dropped > half || (dropped == half && (!halves_to_even || (kept & 1) != 0))) {
        return kept + 1;
    }
    return kept;
}

} // namespace

double software_real(double v) {
    if (v == 0 || !std::isfinite(v)) {
        return v;
    }
    int exponent = 0;
    const double fraction = std::frexp(v, &exponent);       // in [0.5, 1)
    return std::ldexp(std::round(std::ldexp(fraction, 40)), exponent - 40);
}

real software_quotient(std::uint32_t a, std::uint32_t b) {
    check_divisor(b);
    if (a == 0) {
        return {};
    }
    const long_division d = divide(a, b, 40);
    // the next bit decides; a quotient of integers is never exactly half way at 40 bits
    const bool up = 2 * d.remainder >= b;
    return {d.quotient + (up ? 1 : 0), d.shift};
}

std::int64_t software_rounded_product(std::uint16_t i, real r) {
    std::uint64_t product = static_cast <std::uint64_t>(i) * r.mantissa;
    const int bits = std::bit_width(product);
    if (bits > 40) {
        const int dropped = bits - 40;
        product = round_off(product, dropped, false) << dropped;
    }
    return static_cast <std::int64_t>(round_off(product, r.shift, false));
}

real fpu_quotient(std::uint32_t a, std::uint32_t b) {
    check_divisor(b);
    if (a == 0) {
        return {};
    }
    const long_division d = divide(a, b, 64);
    // the 80x87's division: to the nearest 64 bits; a quotient of integers is never exactly half
    // way there, so its ties to even never come up
    const std::uint64_t extended = d.quotient + (2 * d.remainder >= b ? 1 : 0);
    // the System unit's store into a Real adds the first of the 24 bits it drops
    return {round_off(extended, 24, false), d.shift - 24};
}

std::int64_t fpu_rounded_product(std::uint16_t i, real r) {
    // at most 16 + 41 bits: exact in the 80x87's 64
    const std::uint64_t product = static_cast <std::uint64_t>(i) * r.mantissa;
    return static_cast <std::int64_t>(round_off(product, r.shift, true));
}

} // namespace demoscene::turbo_pascal
