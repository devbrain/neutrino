//
// The own effects' Lissajous paths.
//
#include <doctest/doctest.h>

#include <cmath>
#include <numbers>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <gallery/orbit.hh>

TEST_SUITE("demoscene::lib::orbit") {
    TEST_CASE("orbit: centre + amplitude · wave(rate · t + phase), the sine or the cosine") {
        constexpr float pi = std::numbers::pi_v <float>;
        const demoscene::orbit_axis sine{.centre = 10.0f, .amplitude = 5.0f, .rate = 2.0f};
        demoscene::orbit_axis cosine = sine;
        cosine.shape = demoscene::wave::cosine;
        CHECK(demoscene::orbit(0.0f, sine) == 10.0f);
        CHECK(demoscene::orbit(0.0f, cosine) == 15.0f);
        CHECK(demoscene::orbit(pi / 4.0f, sine) == 15.0f);
        CHECK(demoscene::orbit(pi / 4.0f, cosine) == doctest::Approx(10.0f));
        CHECK(demoscene::orbit(pi / 2.0f, cosine) == 5.0f);
        // The phase is added to rate · t: a quarter turn makes the sine a cosine
        demoscene::orbit_axis shifted = sine;
        shifted.phase = pi / 2.0f;
        CHECK(demoscene::orbit(0.0f, shifted) == 15.0f);
        // A negative amplitude mirrors the path about the centre
        demoscene::orbit_axis mirrored = sine;
        mirrored.amplitude = -5.0f;
        CHECK(demoscene::orbit(pi / 4.0f, mirrored) == 5.0f);
    }

    TEST_CASE("orbit: the cosine itself, not a shifted sine, and rate · t as a site's t · rate") {
        const demoscene::orbit_axis x{.centre = 160.0f, .amplitude = 35.0f, .rate = 1.6f};
        const demoscene::orbit_axis y{.centre = 100.0f, .amplitude = 25.0f, .rate = 1.9f,
                                      .shape = demoscene::wave::cosine};
        for (int i = 0; i < 2000; ++i) {
            const float t = 0.01f * static_cast <float>(i);
            CHECK(demoscene::orbit(t, x) == 160.0f + 35.0f * std::sin(t * 1.6f));
            CHECK(demoscene::orbit(t, y) == 100.0f + 25.0f * std::cos(t * 1.9f));
        }
    }

    TEST_CASE("orbit: a point takes x and y from their own axes") {
        const demoscene::orbit_params circle{
            .x = {.centre = 160.0f, .amplitude = 50.0f, .shape = demoscene::wave::cosine},
            .y = {.centre = 100.0f, .amplitude = 50.0f}};
        CHECK(demoscene::orbit(0.0f, circle) == euler::point2 <float>{210.0f, 100.0f});
        const euler::point2 <float> quarter = demoscene::orbit(std::numbers::pi_v <float> / 2.0f, circle);
        CHECK(quarter.x == doctest::Approx(160.0f));
        CHECK(quarter.y == 150.0f);
    }
}
