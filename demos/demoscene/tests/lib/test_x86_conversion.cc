//
// The x86 results the ports give where C leaves them undefined: conversions past a type's
// range, wrapping arithmetic, RETRO's clamps and the 16.16 fixed-point numbers.
//
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

#include <runtime/x86_conversion.hh>

TEST_SUITE("demoscene::lib::x86_conversion") {
    TEST_CASE("x86_int truncates towards 0, and gives the lowest int for no number or one past the range") {
        constexpr int lowest = std::numeric_limits <int>::min();
        CHECK(demoscene::x86_int(2.9) == 2);
        CHECK(demoscene::x86_int(-2.9) == -2);
        CHECK(demoscene::x86_int(2147483647.0) == 2147483647);
        CHECK(demoscene::x86_int(-2147483648.0) == lowest);
        CHECK(demoscene::x86_int(2147483648.0) == lowest);
        CHECK(demoscene::x86_int(-2147483649.0) == lowest);
        CHECK(demoscene::x86_int(std::nan("")) == lowest);
        CHECK(demoscene::x86_int(std::numeric_limits <double>::infinity()) == lowest);
    }

    TEST_CASE("x86_sum, x86_difference and x86_product wrap round 32 bits") {
        constexpr int highest = std::numeric_limits <int>::max();
        constexpr int lowest = std::numeric_limits <int>::min();
        CHECK(demoscene::x86_sum(highest, 1) == lowest);
        CHECK(demoscene::x86_difference(lowest, 1) == highest);
        CHECK(demoscene::x86_product(65536, 65536) == 0);
        CHECK(demoscene::x86_product(-3, 7) == -21);
    }

    TEST_CASE("x86_difference16 wraps round 16 bits, signed") {
        CHECK(demoscene::x86_difference16(5, 7) == -2);
        CHECK(demoscene::x86_difference16(32767, -1) == -32768);
        CHECK(demoscene::x86_difference16(-32768, 1) == 32767);
        CHECK(demoscene::x86_difference16(70000, 0) == 4464);
        CHECK(demoscene::x86_difference16(std::numeric_limits <int>::min(), 1) == -1);
    }

    TEST_CASE("x86_unsigned truncates to 64 bits and keeps the low 32; 0 for no number or one past 64 bits") {
        CHECK(demoscene::x86_unsigned(7.9) == 7u);
        CHECK(demoscene::x86_unsigned(-1.0) == 4294967295u);
        CHECK(demoscene::x86_unsigned(-0.9) == 0u);
        CHECK(demoscene::x86_unsigned(-257.5) == 4294967039u);
        CHECK(demoscene::x86_unsigned(4294967296.0 + 5) == 5u);
        CHECK(demoscene::x86_unsigned(-9223372036854775808.0) == 0u);
        CHECK(demoscene::x86_unsigned(9223372036854775808.0) == 0u);
        CHECK(demoscene::x86_unsigned(9223372036854774784.0) == 4294966272u);  // 2^63 - 1024, its low 32 bits
        CHECK(demoscene::x86_unsigned(std::nan("")) == 0u);
    }

    TEST_CASE("x86_clamp holds a number to its bounds, both included, and truncates it") {
        CHECK(demoscene::x86_clamp(-0.5, 0, 255) == 0);
        CHECK(demoscene::x86_clamp(-1e30, 0, 255) == 0);
        CHECK(demoscene::x86_clamp(255.5, 0, 255) == 255);
        CHECK(demoscene::x86_clamp(1e30, 0, 255) == 255);
        CHECK(demoscene::x86_clamp(254.99, 0, 255) == 254);
        CHECK(demoscene::x86_clamp(12.7, 10, 20) == 12);
        CHECK(demoscene::x86_clamp(9.99, 10, 20) == 10);
        CHECK(demoscene::x86_clamp(20.0, 10, 20) == 20);
        CHECK(demoscene::x86_clamp(-3.5, -10, 0) == -3);
        CHECK(demoscene::x86_clamp(std::nan(""), 0, 255) == std::numeric_limits <int>::min());
        // with the bounds crossed, RETRO's order: below the low one first, then above the high one
        CHECK(demoscene::x86_clamp(5.0, 10, 9) == 10);
        CHECK(demoscene::x86_clamp(9.5, 10, 9) == 10);
        CHECK(demoscene::x86_clamp(12.0, 10, 9) == 9);
    }

    TEST_CASE("fixed16: 16.16 in 32 bits, its whole part rounded down or truncated, its arithmetic wrapping") {
        using demoscene::fixed16;
        CHECK(fixed16::of(3).bits() == 3 * 65536);
        CHECK(fixed16::of(-2).bits() == -2 * 65536);
        CHECK(fixed16::of(0x12345).bits() == 0x23450000);   // the bits past the 16th dropped
        CHECK(fixed16::from_bits(-1).bits() == -1);
        CHECK(fixed16{} == fixed16::of(0));

        const fixed16 minus_a_half = fixed16::from_bits(-32768);
        CHECK(minus_a_half.floor() == -1);
        CHECK(minus_a_half.truncated() == 0);
        const fixed16 two_and_a_half = fixed16::from_bits(2 * 65536 + 32768);
        CHECK(two_and_a_half.floor() == 2);
        CHECK(two_and_a_half.truncated() == 2);
        CHECK(fixed16::from_bits(-3 * 65536 - 1).floor() == -4);
        CHECK(fixed16::from_bits(-3 * 65536 - 1).truncated() == -3);

        CHECK((fixed16::of(2) + two_and_a_half).bits() == 4 * 65536 + 32768);
        CHECK((fixed16::of(2) - two_and_a_half).bits() == -32768);
        CHECK((two_and_a_half * 4).bits() == 10 * 65536);
        CHECK((fixed16::of(-7) / 2).bits() == -7 * 32768);
        CHECK((fixed16::from_bits(-7) / 2).bits() == -3);   // truncated towards 0
        CHECK((fixed16::from_bits(7) / -2).bits() == -3);

        // past 32 bits each wraps, as x86's ints do
        const fixed16 top = fixed16::from_bits(std::numeric_limits <std::int32_t>::max());
        CHECK((top + fixed16::from_bits(1)).bits() == std::numeric_limits <std::int32_t>::min());
        CHECK((fixed16::from_bits(std::numeric_limits <std::int32_t>::min()) - fixed16::from_bits(1)).bits() ==
              std::numeric_limits <std::int32_t>::max());
        CHECK((fixed16::of(32767) * 2).bits() == -131072);
        fixed16 sum = top;
        sum += fixed16::from_bits(2);
        CHECK(sum.bits() == std::numeric_limits <std::int32_t>::min() + 1);
        CHECK(sum.floor() == -32768);

        CHECK_THROWS_AS(static_cast <void>(fixed16::of(1) / 0), std::domain_error);
        CHECK_THROWS_AS(static_cast <void>(fixed16::from_bits(std::numeric_limits <std::int32_t>::min()) / -1),
                        std::domain_error);
        CHECK((fixed16::from_bits(std::numeric_limits <std::int32_t>::min() + 1) / -1).bits() ==
              std::numeric_limits <std::int32_t>::max());
    }

    TEST_CASE("float_to_fp16 scales by 65536 in float and truncates as x86 truncates") {
        CHECK(demoscene::float_to_fp16(1.5f).bits() == 98304);
        CHECK(demoscene::float_to_fp16(-1.5f).bits() == -98304);
        CHECK(demoscene::float_to_fp16(0.00001f).bits() == 0);
        CHECK(demoscene::float_to_fp16(-0.00002f).bits() == -1);
        // 0.1 in float is a little more than 0.1, its 16.16 6553.6000976...
        CHECK(demoscene::float_to_fp16(0.1f).bits() == 6553);
        CHECK(demoscene::float_to_fp16(40000.0f).bits() == std::numeric_limits <std::int32_t>::min());
        CHECK(demoscene::float_to_fp16(std::nanf("")).bits() == std::numeric_limits <std::int32_t>::min());
    }
}
