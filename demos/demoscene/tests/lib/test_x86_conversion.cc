//
// The x86 results the ports give where C leaves them undefined: conversions past a type's
// range, wrapping arithmetic and RETRO's clamps.
//
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <limits>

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
}
