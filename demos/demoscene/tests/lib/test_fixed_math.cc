//
// The 16.16 fixed point of Daniel Vollmer's MATH.ASM and CALC.ASM: products, quotients, square
// roots and turns as the 386 worked them out.
//
#include <doctest/doctest.h>

#include <cstdint>
#include <stdexcept>

#include <geometry/fixed_math.hh>

using namespace demoscene;

TEST_SUITE("demoscene::lib::fixed_math") {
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
}
