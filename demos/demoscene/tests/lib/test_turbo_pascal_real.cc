//
// Turbo Pascal's software Real arithmetic, and the 80x87's Round.
//
#include <doctest/doctest.h>

#include <cmath>
#include <limits>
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

    // The cases below are from a table Borland Pascal 7 wrote of a + b, a − b, a · b, a / b, Sin(a)
    // and Cos(a) for 8152 pairs of Reals, which these functions give for all of them, from its
    // results past a Real's range and from a run of it on the sum's edges
    TEST_CASE("the software sum shifts the lesser Real into 48 bits and rounds halves up") {
        CHECK(tp::software_sum(0x1.6d0a280966p-12, -0x1.6d0a291e76p-12) == -0x1.151p-36);
        CHECK(tp::software_sum(0x1.f090c36e5cp-4, -0x1.0e8fb64186p+26) == -0x1.0e8fb639c4p+26);
        // 43 places apart: the lesser is gone
        CHECK(tp::software_sum(-0x1.0cd712c5eap-3, -0x1.fde8aead38p+40) == -0x1.fde8aead38p+40);
        // 41 places apart, even under a power of 2 the window would have borrowed from, as Borland
        // Pascal 7 gave it; 40 apart it borrows
        CHECK(tp::software_sum(1, -0x1.8p-41) == 1);
        CHECK(tp::software_sum(-1, 0x1.8p-41) == -1);
        CHECK(tp::software_sum(3, -0x1.8p-40) == 3);
        CHECK(tp::software_sum(1, -0x1.8p-40) == 1 - 0x1p-40);
        // half the last place of 1 rounds up
        CHECK(tp::software_sum(1, 0x1p-40) == 1 + 0x1p-39);
        CHECK(tp::software_sum(1, -1) == 0);
        CHECK(tp::software_sum(0, -2.5) == -2.5);
        // under 2^-128: 0
        CHECK(tp::software_sum(0x1p-128, -0x1.8p-128) == 0);
        CHECK(tp::software_sum(0x1.8p-127, -0x1.fffep-128) == 0x1.0002p-128);
    }

    TEST_CASE("the software product and ratio round 48 bits, or 42, halves up") {
        CHECK(tp::software_product(0x1.2883861526p+2, 0x1.1e25480f58p+29) == 0x1.4b6e1e44c4p+31);
        CHECK(tp::software_ratio(0x1.2883861526p+2, 0x1.1e25480f58p+29) == 0x1.09469db8ecp-27);
        CHECK(tp::software_ratio(50, 7) == 0x1.c924924924p+2);
        CHECK(tp::software_product(-3, 0.5) == -1.5);
        CHECK(tp::software_product(0x1p-128, 0.5) == 0);
        CHECK(tp::software_ratio(0x1p-128, 4) == 0);
        CHECK(tp::software_ratio(0, 3) == 0);
    }

    TEST_CASE("the software Sin and Cos fall where Borland Pascal's fell") {
        const double pi = tp::software_real(std::numbers::pi);
        const auto degrees = [pi](int k) { return tp::software_ratio(tp::software_product(k, pi), 180); };
        CHECK(degrees(30) == 0x1.0c152382d6p-1);
        CHECK(tp::software_sin(degrees(30)) == 0x1.fffffffffcp-2);
        CHECK(tp::software_cos(degrees(30)) == 0x1.bb67ae8584p-1);
        // 150° makes a half, where a double's sine is a hair under
        CHECK(tp::software_sin(degrees(150)) == 0.5);
        CHECK(std::sin(5 * std::numbers::pi / 6) < 0.5);
        CHECK(tp::software_cos(degrees(120)) == -0x1.fffffffff4p-2);
        CHECK(tp::software_cos(degrees(300)) == 0.5);
        // -30° is brought round to 330°, so its sine is not the negated sine of 30°
        CHECK(tp::software_sin(-degrees(30)) == -0x1.fffffffff4p-2);
        CHECK(tp::software_sin(-0x1.aedb05927ap+8) == 0x1.c42ddc36fp-2);
        CHECK(tp::software_cos(-0x1.aedb05927ap+8) == -0x1.cb6096e4bap-1);
        // the peaks stop short of 1
        CHECK(tp::software_cos(0) == 0x1.fffffffff4p-1);
        CHECK(tp::software_sin(tp::software_ratio(pi, 2)) == 0x1.fffffffff4p-1);
        CHECK(tp::software_cos(pi) == -0x1.fffffffff2p-1);
        CHECK(tp::software_sin(pi) == 0);
        CHECK(tp::software_sin(0) == 0);
        // under 2^-21 an angle is its own sine
        CHECK(tp::software_sin(0x1.8p-22) == 0x1.8p-22);
    }

    TEST_CASE("the software arithmetic takes Reals only, and overflows past them") {
        CHECK_THROWS_AS((void) tp::software_sum(1 + 0x1p-45, 0), std::invalid_argument);
        CHECK_THROWS_AS((void) tp::software_product(0x1p-129, 1), std::invalid_argument);
        CHECK_THROWS_AS((void) tp::software_sin(0x1p127), std::invalid_argument);
        CHECK_THROWS_AS((void) tp::software_cos(std::numeric_limits <double>::infinity()), std::invalid_argument);
        CHECK_THROWS_AS((void) tp::software_ratio(1, 0), std::invalid_argument);
        CHECK_THROWS_AS((void) tp::software_product(0x1p126, 2), std::overflow_error);
        CHECK_THROWS_AS((void) tp::software_sum(0x1.fffffffffep126, 0x1.fffffffffep126), std::overflow_error);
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
