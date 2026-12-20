//
// Created by igor on 20/12/2026.
//

#include <doctest/doctest.h>
#include <neutrino/random.hh>

#include <cmath>
#include <limits>
#include <thread>
#include <utility>
#include <vector>

namespace {
    // One of each call, so two generators can be compared step by step.
    struct draws {
        int die;
        float in_range;
        float unit;
        bool coin;
        float normal;

        bool operator ==(const draws&) const = default;
    };

    draws draw(neutrino::random_generator& g) {
        const int die = g.between(1, 6);
        const float in_range = g.between(-5.0f, 5.0f);
        const float unit = g.unit();
        const bool coin = g.chance(0.5f);
        const float normal = g.normal(10.0f, 2.0f);
        return {die, in_range, unit, coin, normal};
    }

    draws draw_free() {
        const int die = neutrino::random::between(1, 6);
        const float in_range = neutrino::random::between(-5.0f, 5.0f);
        const float unit = neutrino::random::unit();
        const bool coin = neutrino::random::chance(0.5f);
        const float normal = neutrino::random::normal(10.0f, 2.0f);
        return {die, in_range, unit, coin, normal};
    }

    std::vector<draws> sequence(neutrino::random_generator& g, int n) {
        std::vector<draws> out;
        for (int i = 0; i < n; ++i) out.push_back(draw(g));
        return out;
    }
}

TEST_SUITE("neutrino::random_generator") {
    TEST_CASE("the same seed gives the same sequence; another seed another") {
        neutrino::random_generator a{42};
        neutrino::random_generator b{42};
        neutrino::random_generator c{43};
        const auto first = sequence(a, 100);
        CHECK(first == sequence(b, 100));
        CHECK(first != sequence(c, 100));
    }

    TEST_CASE("seed() starts a sequence again") {
        neutrino::random_generator a{7};
        const auto first = sequence(a, 20);
        a.seed(7);
        CHECK(sequence(a, 20) == first);
    }

    TEST_CASE("a copy continues the same sequence; a moved-to generator too") {
        neutrino::random_generator a{3};
        (void) sequence(a, 5);
        neutrino::random_generator copy{a};
        neutrino::random_generator assigned{99};
        assigned = a;
        const auto next = sequence(a, 10);
        CHECK(sequence(copy, 10) == next);
        CHECK(sequence(assigned, 10) == next);

        neutrino::random_generator source{5};
        neutrino::random_generator twin{5};
        neutrino::random_generator moved{std::move(source)};
        CHECK(sequence(moved, 10) == sequence(twin, 10));
    }

    TEST_CASE("integers include both ends") {
        neutrino::random_generator g{1};
        bool seen[7] = {};
        for (int i = 0; i < 2000; ++i) {
            const int v = g.between(1, 6);
            REQUIRE(v >= 1);
            REQUIRE(v <= 6);
            seen[v] = true;
        }
        for (int v = 1; v <= 6; ++v) CHECK(seen[v]);
        CHECK(g.between(5, 5) == 5);
        CHECK(g.between(-3, -3) == -3);
        // The whole int range: both signs come up.
        bool negative = false;
        bool positive = false;
        for (int i = 0; i < 100; ++i) {
            const int v = g.between(std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
            negative = negative || v < 0;
            positive = positive || v > 0;
        }
        CHECK(negative);
        CHECK(positive);
    }

    TEST_CASE("floats are in [min, max)") {
        neutrino::random_generator g{2};
        for (int i = 0; i < 10000; ++i) {
            const float v = g.between(-2.5f, 7.5f);
            REQUIRE(v >= -2.5f);
            REQUIRE(v < 7.5f);
            const float u = g.unit();
            REQUIRE(u >= 0.0f);
            REQUIRE(u < 1.0f);
        }
        CHECK(g.between(3.0f, 3.0f) == 3.0f);
        // A range one float wide: min + (max - min) * u rounds up to max for u >= 0.5, and
        // max is outside the range.
        const float next = std::nextafter(1.0f, 2.0f);
        for (int i = 0; i < 200; ++i) {
            REQUIRE(g.between(1.0f, next) == 1.0f);
        }
    }

    TEST_CASE("a float range gives the same values whether or not multiply-add is fused") {
        // (max - min) * u + min, rounded once: compare with that computed in long double.
        neutrino::random_generator g{12};
        neutrino::random_generator words{12};
        for (int i = 0; i < 2000; ++i) {
            const float v = g.between(-2.5f, 7.5f);
            const float u = words.unit();
            const auto exact = static_cast<float>(static_cast<long double>(-2.5f)
                                                  + static_cast<long double>(10.0f) * static_cast<long double>(u));
            const float expected = exact < 7.5f ? exact : std::nextafter(7.5f, -2.5f);
            REQUIRE(v == expected);
        }
    }

    TEST_CASE("chance(0) never, chance(1) always, chance(p) about p of the time") {
        neutrino::random_generator g{4};
        int quarter = 0;
        for (int i = 0; i < 20000; ++i) {
            REQUIRE_FALSE(g.chance(0.0f));
            REQUIRE(g.chance(1.0f));
            if (g.chance(0.25f)) ++quarter;
        }
        CHECK(quarter == doctest::Approx(5000).epsilon(0.05));
    }

    TEST_CASE("normal() centres on the mean with the given spread") {
        neutrino::random_generator g{6};
        const int n = 20000;
        double sum = 0.0;
        double squares = 0.0;
        for (int i = 0; i < n; ++i) {
            const auto v = static_cast<double>(g.normal(10.0f, 2.0f));
            sum += v;
            squares += v * v;
        }
        const double mean = sum / n;
        const double stddev = std::sqrt(squares / n - mean * mean);
        CHECK(mean == doctest::Approx(10.0).epsilon(0.01));
        CHECK(stddev == doctest::Approx(2.0).epsilon(0.03));
        CHECK(g.normal(4.0f, 0.0f) == 4.0f);
    }

    TEST_CASE("arguments outside the rules fail") {
        neutrino::random_generator g{8};
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float inf = std::numeric_limits<float>::infinity();
        const float big = std::numeric_limits<float>::max();
        CHECK_THROWS((void) g.between(6, 1));
        CHECK_THROWS((void) g.between(2.0f, 1.0f));
        CHECK_THROWS((void) g.between(nan, 1.0f));
        CHECK_THROWS((void) g.between(0.0f, inf));
        CHECK_THROWS((void) g.between(-big, big));
        CHECK_THROWS((void) g.chance(-0.1f));
        CHECK_THROWS((void) g.chance(1.5f));
        CHECK_THROWS((void) g.chance(nan));
        CHECK_THROWS((void) g.normal(0.0f, -1.0f));
        CHECK_THROWS((void) g.normal(nan, 1.0f));
        CHECK_THROWS((void) g.normal(0.0f, inf));
        CHECK_THROWS((void) g.normal(big / 2.0f, big / 2.0f));
        CHECK_THROWS((void) g.normal(0.0f, big));
        CHECK_THROWS((void) neutrino::random::between(6, 1));
        CHECK_THROWS((void) neutrino::random::chance(2.0f));
    }
}

TEST_SUITE("neutrino::random") {
    TEST_CASE("random::seed(s) gives random_generator{s}'s sequence") {
        neutrino::random::seed(42);
        neutrino::random_generator g{42};
        for (int i = 0; i < 50; ++i) {
            REQUIRE(draw_free() == draw(g));
        }
    }

    TEST_CASE("each thread has its own sequence") {
        neutrino::random::seed(42);
        neutrino::random_generator expected{42};
        (void) draw_free();
        (void) draw(expected);
        std::thread other([] {
            neutrino::random::seed(1);
            for (int i = 0; i < 100; ++i) (void) draw_free();
        });
        other.join();
        for (int i = 0; i < 10; ++i) {
            REQUIRE(draw_free() == draw(expected));
        }
    }
}
