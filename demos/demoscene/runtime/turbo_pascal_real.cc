#include "turbo_pascal_real.hh"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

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

/// A Real taken apart: (-1)^negative · mantissa / 2^39 · 2^(exponent − 129), the mantissa of 40
/// bits, its top one set; an exponent of 0 is 0.
struct unpacked_real {
    bool negative = false;
    int exponent = 0;
    std::uint64_t mantissa = 0;
};

constexpr int bias = 129;                   // the exponent of 1
constexpr int mantissa_bits = 40;
constexpr int window_bits = 48;             // the software arithmetic's registers, 8 bits below the mantissa
constexpr std::uint64_t window_top = std::uint64_t{1} << (window_bits - 1);

unpacked_real unpack(double v) {
    if (v == 0) {
        return {};
    }
    if (!std::isfinite(v)) {
        throw std::invalid_argument("turbo_pascal: not a Real");
    }
    int power = 0;                          // v = f · 2^power, f in [0.5, 1)
    const double mantissa = std::ldexp(std::frexp(std::abs(v), &power), mantissa_bits);
    const int exponent = power - 1 + bias;
    if (mantissa != std::floor(mantissa) || exponent < 1 || exponent > 255) {
        throw std::invalid_argument("turbo_pascal: not a Real");
    }
    return {v < 0, exponent, static_cast <std::uint64_t>(mantissa)};
}

double pack(const unpacked_real& r) {
    if (r.exponent == 0) {
        return 0;
    }
    const double v = std::ldexp(static_cast <double>(r.mantissa), r.exponent - bias - (mantissa_bits - 1));
    return r.negative ? -v : v;
}

unpacked_real negated(unpacked_real r) {
    if (r.exponent != 0) {
        r.negative = !r.negative;
    }
    return r;
}

/// A result of @p bits in the 48-bit window, its top bit set, rounded to the mantissa's 40 bits
/// as the System unit rounds it: 128 added below them.
unpacked_real rounded(bool negative, int exponent, std::uint64_t bits) {
    bits += std::uint64_t{1} << (window_bits - mantissa_bits - 1);
    if ((bits >> window_bits) != 0) {
        bits >>= 1;
        ++exponent;
    }
    if (exponent <= 0) {
        return {};
    }
    if (exponent > 255) {
        throw std::overflow_error("turbo_pascal: a Real overflowed");
    }
    return {negative, exponent, bits >> (window_bits - mantissa_bits)};
}

unpacked_real sum(const unpacked_real& a, const unpacked_real& b) {
    if (b.exponent == 0) {
        return a;
    }
    if (a.exponent == 0) {
        return b;
    }
    const bool a_lesser = a.exponent <= b.exponent;
    const unpacked_real& lesser = a_lesser ? a : b;
    const unpacked_real& greater = a_lesser ? b : a;
    const int shift = greater.exponent - lesser.exponent;
    if (shift > mantissa_bits) {
        return greater;
    }
    const int below = window_bits - mantissa_bits;
    const std::uint64_t small = (lesser.mantissa << below) >> shift;
    const std::uint64_t large = greater.mantissa << below;
    int exponent = greater.exponent;
    if (lesser.negative == greater.negative) {
        std::uint64_t bits = small + large;
        if ((bits >> window_bits) != 0) {
            bits >>= 1;
            ++exponent;
        }
        return rounded(lesser.negative, exponent, bits);
    }
    // the lesser less the greater, its sign the lesser's unless the difference is negative
    bool negative = lesser.negative;
    std::uint64_t bits = 0;
    if (small >= large) {
        bits = small - large;
    } else {
        bits = large - small;
        negative = !negative;
    }
    if (bits == 0) {
        return {};
    }
    while ((bits & window_top) == 0) {
        bits <<= 1;
        if (--exponent == 0) {
            return {};
        }
    }
    return rounded(negative, exponent, bits);
}

unpacked_real product(const unpacked_real& a, const unpacked_real& b) {
    if (a.exponent == 0 || b.exponent == 0) {
        return {};
    }
    // the top 48 of the product's 80 bits, from 20-bit halves: hi·2^40 + mid·2^20 + lo
    constexpr int half = mantissa_bits / 2;
    constexpr std::uint64_t half_mask = (std::uint64_t{1} << half) - 1;
    const std::uint64_t mid = (a.mantissa >> half) * (b.mantissa & half_mask) +
                              (a.mantissa & half_mask) * (b.mantissa >> half);
    const std::uint64_t lo = (a.mantissa & half_mask) * (b.mantissa & half_mask);
    constexpr int dropped = 2 * mantissa_bits - window_bits;
    std::uint64_t bits = ((a.mantissa >> half) * (b.mantissa >> half) << (2 * half - dropped)) +
                         (((mid << half) + lo) >> dropped);
    int exponent = a.exponent + b.exponent - bias + 1;
    if ((bits & window_top) == 0) {
        bits <<= 1;
        --exponent;
    }
    return rounded(a.negative != b.negative, exponent, bits);
}

unpacked_real ratio(const unpacked_real& a, const unpacked_real& b) {
    if (b.exponent == 0) {
        throw std::invalid_argument("turbo_pascal: a division by 0");
    }
    if (a.exponent == 0) {
        return {};
    }
    // a · 2^41 / b, cut off, a bit at a time as the System unit divides: 42 bits, 41 when the
    // quotient is under 1
    std::uint64_t q = 0;
    std::uint64_t remainder = a.mantissa;
    for (int bit = 0; bit < mantissa_bits + 2; ++bit) {
        q <<= 1;
        if (remainder >= b.mantissa) {
            remainder -= b.mantissa;
            q |= 1;
        }
        remainder <<= 1;
    }
    int exponent = a.exponent - b.exponent + bias;
    if ((q >> (mantissa_bits + 1)) == 0) {
        q <<= 1;
        --exponent;
    }
    return rounded(a.negative != b.negative, exponent, q << (window_bits - mantissa_bits - 2));
}

bool less(const unpacked_real& a, const unpacked_real& b) {
    return pack(a) < pack(b);
}

/// Int(@p r): the bits below the units cleared.
unpacked_real whole_part(unpacked_real r) {
    const int whole_bits = r.exponent - (bias - 1);
    if (whole_bits >= mantissa_bits) {
        return r;
    }
    if (whole_bits <= 0) {
        return {};
    }
    r.mantissa &= ~((std::uint64_t{1} << (mantissa_bits - whole_bits)) - 1);
    return r;
}

unpacked_real fraction_part(const unpacked_real& r) {
    return sum(r, negated(whole_part(r)));
}

constexpr std::uint64_t pi_mantissa = 0xC90FDAA221;     // π rounded to 40 bits
constexpr unpacked_real real_two_pi{false, bias + 2, pi_mantissa};
constexpr unpacked_real real_pi{false, bias + 1, pi_mantissa};
constexpr unpacked_real real_half_pi{false, bias, pi_mantissa};
constexpr int least_series_exponent = 0x6C;         // under 2^-21 a sine is its angle

// The System unit's series for Sin, from the term in x^15 down to that in x^3
constexpr std::array <unpacked_real, 7> sine_terms{{
    {true, 0x58, 0xD73F9F399D}, {false, 0x60, 0xB092309D43}, {true, 0x67, 0xD732283FAA},
    {false, 0x6E, 0xB8EF1D2AB6}, {true, 0x74, 0xD00D00D00D}, {false, 0x7A, 0x8888888888},
    {true, 0x7E, 0xAAAAAAAAAB}}};

unpacked_real sine_series(const unpacked_real& x) {
    const unpacked_real square = product(x, x);
    unpacked_real acc = product(sine_terms[0], square);
    for (std::size_t i = 1; i < sine_terms.size(); ++i) {
        acc = product(sum(acc, sine_terms[i]), square);
    }
    return product(sum(acc, {false, bias, std::uint64_t{1} << (mantissa_bits - 1)}), x);
}

unpacked_real sine(unpacked_real x) {
    if (x.exponent < least_series_exponent) {
        return x;
    }
    if (!less({false, x.exponent, x.mantissa}, real_two_pi)) {
        x = product(fraction_part(ratio(x, real_two_pi)), real_two_pi);
    }
    if (x.negative) {
        x = sum(x, real_two_pi);
    }
    const bool upper = !less(x, real_pi);
    if (upper) {
        x = sum(x, negated(real_pi));
    }
    if (!less(x, real_half_pi)) {
        x = sum(negated(x), real_pi);
    }
    if (x.exponent >= least_series_exponent) {
        x = sine_series(x);
    }
    return upper ? negated(x) : x;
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

double software_sum(double a, double b) {
    return pack(sum(unpack(a), unpack(b)));
}

double software_product(double a, double b) {
    return pack(product(unpack(a), unpack(b)));
}

double software_ratio(double a, double b) {
    return pack(ratio(unpack(a), unpack(b)));
}

double software_sin(double x) {
    return pack(sine(unpack(x)));
}

double software_cos(double x) {
    return pack(sine(negated(sum(unpack(x), negated(real_half_pi)))));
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
