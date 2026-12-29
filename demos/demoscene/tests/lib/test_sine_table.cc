//
// The one sine table builder: its angle, rounding, offset and conversion.
//
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <stdexcept>
#include <vector>

#include <geometry/sine_table.hh>

TEST_SUITE("demoscene::lib::sine_table") {
    TEST_CASE("an entry is the rounding of amplitude times the wave, plus the offset") {
        std::array <int, 256> table{};
        demoscene::fill_sine_table(table, {.amplitude = 100, .offset = 7, .period = 255});
        for (std::size_t i = 0; i < table.size(); ++i) {
            CAPTURE(i);
            const double angle = static_cast <double>(2 * i) * std::numbers::pi / 255;
            CHECK(table[i] == static_cast <int>(std::lround(100 * std::sin(angle))) + 7);
        }
        CHECK(table[0] == 7);
        CHECK(table[255] == 7);                         // a whole turn: the period, not the table
        CHECK(table[64] == 107);                        // 99.998 rounds up
    }

    TEST_CASE("the period defaults to the table's size, and turns repeat the wave") {
        std::array <int, 256> one{};
        std::array <int, 256> two{};
        demoscene::fill_sine_table(one, {.amplitude = 128});
        demoscene::fill_sine_table(two, {.amplitude = 128, .turns = 2});
        for (std::size_t i = 0; i < 128; ++i) {
            CAPTURE(i);
            CHECK(two[i] == one[2 * i]);
        }
        CHECK(one[64] == 128);
        CHECK(one[192] == -128);
        std::array <int, 256> cosine{};
        demoscene::fill_sine_table(cosine, {.amplitude = 128, .shape = demoscene::wave::cosine});
        CHECK(cosine[0] == 128);
        CHECK(cosine[64] == 0);
        CHECK(cosine[128] == -128);
    }

    TEST_CASE("halves round away from 0, or every value toward 0") {
        // A quarter turn's sine is 1 exactly, three quarters' -1
        std::array <int, 4> nearest{};
        std::array <int, 4> toward_zero{};
        demoscene::fill_sine_table(nearest, {.amplitude = 2.5});
        demoscene::fill_sine_table(toward_zero, {.amplitude = 2.5, .rounding = demoscene::table_rounding::toward_zero});
        CHECK(nearest == std::array <int, 4>{0, 3, 0, -3});
        CHECK(toward_zero == std::array <int, 4>{0, 2, 0, -2});
        // sin(π/6) is a hair under 0.5, so 3 of it rounds to 1, and 3·sin(11π/6) a hair past -1.5
        std::array <int, 12> sixths{};
        demoscene::fill_sine_table(sixths, {.amplitude = 3});
        CHECK(sixths == std::array <int, 12>{0, 1, 3, 3, 3, 1, 0, -1, -3, -3, -3, -2});
    }

    TEST_CASE("a byte table wraps as the ports' casts wrap, a floating one is not rounded") {
        std::array <std::uint8_t, 256> bytes{};
        demoscene::fill_sine_table(bytes, {.amplitude = 128, .offset = 128, .period = 255});
        CHECK(bytes[0] == 128);
        CHECK(bytes[64] == 0);                          // round(127.996) + 128 is 256, a byte's 0
        CHECK(bytes[191] == 0);
        std::vector <float> reals(360);
        demoscene::fill_sine_table(reals, {.amplitude = 0.5});
        CHECK(reals[90] == 0.5f);
        CHECK(reals[30] == static_cast <float>(0.5 * std::sin(60 * std::numbers::pi / 360)));
        std::array <double, 4> offset{};
        demoscene::fill_sine_table(offset, {.offset = 2});
        CHECK(offset == std::array <double, 4>{2, 3, 2 + std::sin(std::numbers::pi), 1});
    }

    TEST_CASE("an empty table is left, and turns below 1 throw") {
        std::vector <int> none;
        demoscene::fill_sine_table(none, {});
        CHECK(none.empty());
        std::array <int, 4> table{};
        CHECK_THROWS_AS(demoscene::fill_sine_table(table, {.turns = 0}), std::invalid_argument);
        CHECK(table == std::array <int, 4>{});
    }
}
