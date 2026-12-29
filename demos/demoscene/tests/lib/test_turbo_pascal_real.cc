//
// Turbo Pascal's software Real arithmetic, and the 80x87's Round.
//
#include <doctest/doctest.h>

#include <cmath>
#include <numbers>
#include <stdexcept>

#include <runtime/turbo_pascal_real.hh>

TEST_SUITE("demoscene::lib::turbo_pascal_real") {
    namespace tp = demoscene::turbo_pascal;

    // The cases are from a table Borland Pascal 7 wrote of Round(i * (w / d)) for w of 320 and
    // 200, d and i up to 1024, which the software arithmetic gives for all of them.
    TEST_CASE("the software quotient is rounded to 40 significant bits") {
        // 5/14 · 2^41 = 785365448411.43
        const tp::real r = tp::software_quotient(320, 896);
        CHECK(r.mantissa == 785365448411u);
        CHECK(r.shift == 41);
        const tp::real exact = tp::software_quotient(320, 128);
        CHECK(exact.mantissa == 687194767360u);   // 2.5 · 2^38
        CHECK(exact.shift == 38);
        CHECK_THROWS_AS((void) tp::software_quotient(1, 0), std::invalid_argument);
        CHECK_THROWS_AS((void) tp::software_quotient(0, 0), std::invalid_argument);
    }

    TEST_CASE("the software Round takes halves away from 0, and a product a hair under one down") {
        CHECK(tp::software_rounded_product(1, tp::software_quotient(320, 128)) == 3);
        CHECK(tp::software_rounded_product(3, tp::software_quotient(320, 128)) == 8);
        // 21 · 320/896 is 7.5, but the quotient rounded to 40 bits makes it a hair under
        CHECK(tp::software_rounded_product(21, tp::software_quotient(320, 896)) == 7);
        CHECK(tp::software_rounded_product(77, tp::software_quotient(320, 896)) == 27);
        CHECK(tp::software_rounded_product(5, tp::software_quotient(1, 2)) == 3);
        CHECK(tp::software_rounded_product(0, tp::software_quotient(1, 3)) == 0);
        // halves, as BP7 rounded them: 3·(200/48)'s 41-bit product rounds up to 12.5, then to 13;
        // 3·(320/384)'s 42-bit one rounds up to 2.5, then to 3
        CHECK(tp::software_rounded_product(3, tp::software_quotient(200, 48)) == 13);
        CHECK(tp::software_rounded_product(3, tp::software_quotient(320, 384)) == 3);
    }

    TEST_CASE("a software Real keeps 40 significant bits, rounding halves away from 0") {
        // PLOT's sine of π/6: a double's, just under a half, is the half as a Real
        CHECK(tp::software_real(std::sin(std::numbers::pi / 6)) == 0.5);
        CHECK(tp::software_real(-std::sin(std::numbers::pi / 6)) == -0.5);
        CHECK(std::sin(std::numbers::pi / 6) < 0.5);
        const double ulp = std::ldexp(1.0, -39);            // of a Real in [1, 2)
        CHECK(tp::software_real(1 + ulp) == 1 + ulp);
        CHECK(tp::software_real(1 + ulp / 2) == 1 + ulp);   // a half, away from 0
        CHECK(tp::software_real(-1 - ulp / 2) == -1 - ulp);
        CHECK(tp::software_real(1 + ulp / 4) == 1);
        CHECK(tp::software_real(1 + 3 * ulp / 4) == 1 + ulp);
        CHECK(tp::software_real(0.0) == 0.0);
        CHECK(tp::software_real(std::ldexp(1 + ulp / 2, 100)) == std::ldexp(1 + ulp, 100));
        CHECK(tp::software_real(std::ldexp(1 + ulp / 4, -100)) == std::ldexp(1.0, -100));
    }

    TEST_CASE("the 80x87's Round takes halves to even") {
        const tp::real half = tp::fpu_quotient(1, 2);
        CHECK(tp::fpu_rounded_product(1, half) == 0);
        CHECK(tp::fpu_rounded_product(3, half) == 2);
        CHECK(tp::fpu_rounded_product(5, half) == 2);
        CHECK(tp::fpu_rounded_product(1, tp::fpu_quotient(5, 2)) == 2);
        CHECK(tp::fpu_rounded_product(21, tp::fpu_quotient(320, 896)) == 7);
        const tp::real third = tp::fpu_quotient(1, 3);
        CHECK(third.mantissa == 733007751851u);   // 2^41 / 3 = 733007751850.67
        CHECK(third.shift == 41);
        CHECK_THROWS_AS((void) tp::fpu_quotient(1, 0), std::invalid_argument);
        CHECK_THROWS_AS((void) tp::fpu_quotient(0, 0), std::invalid_argument);
    }
}
