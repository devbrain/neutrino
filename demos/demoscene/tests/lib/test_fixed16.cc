//
// 16.16 fixed point: the numbers whose arithmetic wraps as x86's does, and the products,
// quotients, square roots and turns of Daniel Vollmer's MATH.ASM and CALC.ASM as the 386 worked
// them out.
//
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

#include <geometry/fixed16.hh>

using namespace demoscene;

TEST_SUITE("demoscene::lib::fixed16") {
    TEST_CASE("a product keeps bits 16 to 47 of the 64-bit one") {
        CHECK(fixed_multiply(3 * 65536, 32768) == 98304);
        // shifted down, not rounded toward 0
        CHECK(fixed_multiply(-1, 1) == -1);
        // 2^46 - 2^16: its bits 16 to 47 are 0xFFFF0000
        CHECK(fixed_multiply(0x7fffffff, 0x7fffffff) == -65536);
        CHECK(fixed_square(-2 * 65536) == 4 * 65536);
    }

    TEST_CASE("a quotient rounds toward 0, and throws where IDIV traps") {
        CHECK(fixed_divide(65536, 2 * 65536) == 32768);
        CHECK(fixed_divide(-1, 3 * 65536) == 0);
        CHECK(fixed_divide(-65536, 3 * 65536) == -21845);
        CHECK_THROWS_AS(static_cast <void>(fixed_divide(1, 0)), std::domain_error);
        CHECK_THROWS_AS(static_cast <void>(fixed_divide(0x40000000, 1)), std::domain_error);
        CHECK(fixed_quotient(-7, 2) == -3);
    }

    TEST_CASE("a square root takes Newton's steps from the number, at most 8") {
        CHECK(fixed_sqrt(0) == 0);
        CHECK(fixed_sqrt(65536) == 65536);
        CHECK(fixed_sqrt(4 * 65536) == 2 * 65536);
        CHECK(fixed_sqrt(2 * 65536) == 92681);
        // 8 steps from 32768 stop short of its root, 181.02 (11863283)
        CHECK(fixed_sqrt(0x7fffffff) == 13353709);
    }

    TEST_CASE("a turn is Rz(c)·Ry(b)·Rx(a), each entry's products worked out as SetMatrix did") {
        const fixed_angle none{0, 65535};
        const fixed_angle quarter{65535, 0};
        // 65535 times itself shifted down is 65534
        CHECK(fixed_turn(none, none, none) ==
              fixed_matrix{{{65534, 0, 0}, {0, 65534, 0}, {0, 0, 65534}}});
        const fixed_matrix about_z = fixed_turn(none, none, quarter);
        CHECK(about_z == fixed_matrix{{{0, -65534, 0}, {65534, 0, 0}, {0, 0, 65534}}});
        CHECK(fixed_rotate(about_z, {65536, 0, 0}) == fixed_vector{0, 65534, 0});
        const fixed_matrix about_x = fixed_turn(quarter, none, none);
        CHECK(about_x == fixed_matrix{{{65534, 0, 0}, {0, 0, -65534}, {0, 65534, 0}}});
        const fixed_matrix about_y = fixed_turn(none, quarter, none);
        // sb·cc first: 65534, then times ca, 65533
        CHECK(about_y == fixed_matrix{{{0, 0, 65533}, {0, 65534, 0}, {-65535, 0, 0}}});
        // each row's products summed, wrapping
        CHECK(fixed_rotate(fixed_matrix{{{65536, 65536, 0}, {0, 0, 0}, {0, 0, 0}}}, {0x7fffffff, 1, 0}).x ==
              INT32_MIN);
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

    TEST_CASE("to_fixed16 scales by 65536 in float and truncates as x86 truncates") {
        CHECK(demoscene::to_fixed16(1.5f).bits() == 98304);
        CHECK(demoscene::to_fixed16(-1.5f).bits() == -98304);
        CHECK(demoscene::to_fixed16(0.00001f).bits() == 0);
        CHECK(demoscene::to_fixed16(-0.00002f).bits() == -1);
        // 0.1 in float is a little more than 0.1, its 16.16 6553.6000976...
        CHECK(demoscene::to_fixed16(0.1f).bits() == 6553);
        CHECK(demoscene::to_fixed16(40000.0f).bits() == std::numeric_limits <std::int32_t>::min());
        CHECK(demoscene::to_fixed16(std::nanf("")).bits() == std::numeric_limits <std::int32_t>::min());
    }
}
