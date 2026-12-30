//
// The own 3D effects' spin: an orientation that an angular velocity turns, the velocity steered
// by the arrows and bounded.
//
#include <doctest/doctest.h>

#include <cmath>
#include <numbers>

#include <euler/quaternion/quaternion.hh>
#include <euler/vector/vector.hh>
#include <gallery/spin.hh>

namespace {
    using vec3 = euler::vec3 <float>;
    using vec2 = euler::vec2 <float>;

    bool is(const vec3& v, float x, float y, float z) {
        return v.x() == x && v.y() == y && v.z() == z;
    }

    bool near_to(const vec3& v, float x, float y, float z) {
        return std::abs(v.x() - x) < 1e-5f && std::abs(v.y() - y) < 1e-5f && std::abs(v.z() - z) < 1e-5f;
    }
}

TEST_SUITE("demoscene::lib::spin") {
    TEST_CASE("spin: no turn at first, the velocity as given") {
        const demoscene::spin s(vec3{0.5f, 0.8f, 0.3f});
        CHECK(is(s.angular_velocity(), 0.5f, 0.8f, 0.3f));
        CHECK(is(s.orientation().rotate(vec3{1.0f, 2.0f, 3.0f}), 1.0f, 2.0f, 3.0f));
    }

    TEST_CASE("steer: arrows.x turns about y and arrows.y about x, steer_rate a second, z kept") {
        demoscene::spin s(vec3{0.0f, 0.0f, 0.25f});
        s.steer(vec2{1.0f, 0.0f}, 0.5f);           // Right for half a second: 1 rad/s about y
        CHECK(is(s.angular_velocity(), 0.0f, 1.0f, 0.25f));
        s.steer(vec2{0.0f, -1.0f}, 0.25f);         // Up for a quarter second: -0.5 rad/s about x
        CHECK(is(s.angular_velocity(), -0.5f, 1.0f, 0.25f));
        s.steer(vec2{-1.0f, 1.0f}, 0.25f);         // Left and Down
        CHECK(is(s.angular_velocity(), 0.0f, 0.5f, 0.25f));
        s.steer(vec2{0.0f, 0.0f}, 10.0f);          // nothing held
        CHECK(is(s.angular_velocity(), 0.0f, 0.5f, 0.25f));
    }

    TEST_CASE("steer: each component stays within max_speed, in both directions") {
        demoscene::spin s(vec3{7.0f, -7.0f, 0.3f});
        s.steer(vec2{-1.0f, 1.0f}, 1.0f);          // +2 about x and -2 about y, past the bound
        CHECK(is(s.angular_velocity(), demoscene::spin::max_speed, -demoscene::spin::max_speed, 0.3f));
        s.steer(vec2{1.0f, -1.0f}, 1.0f);          // back within it
        CHECK(is(s.angular_velocity(), 6.0f, -6.0f, 0.3f));
    }

    TEST_CASE("advance: a velocity of π/2 about y for a second is a quarter turn, x to -z") {
        demoscene::spin s(vec3{0.0f, std::numbers::pi_v <float> / 2.0f, 0.0f});
        s.advance(0.5f);
        s.advance(0.5f);
        CHECK(near_to(s.orientation().rotate(vec3{1.0f, 0.0f, 0.0f}), 0.0f, 0.0f, -1.0f));
        CHECK(near_to(s.orientation().rotate(vec3{0.0f, 1.0f, 0.0f}), 0.0f, 1.0f, 0.0f));
        CHECK(is(s.angular_velocity(), 0.0f, std::numbers::pi_v <float> / 2.0f, 0.0f));
    }

    TEST_CASE("advance: the velocity's axis is the turn's, here x; a velocity of 1e-4 or less does not turn") {
        demoscene::spin about_x(vec3{-std::numbers::pi_v <float>, 0.0f, 0.0f});
        about_x.advance(0.5f);                     // a quarter turn backwards about x: y to -z
        CHECK(near_to(about_x.orientation().rotate(vec3{0.0f, 1.0f, 0.0f}), 0.0f, 0.0f, -1.0f));

        demoscene::spin still(vec3{1e-4f, 0.0f, 0.0f});
        still.advance(1000.0f);
        CHECK(is(still.orientation().rotate(vec3{0.0f, 1.0f, 0.0f}), 0.0f, 1.0f, 0.0f));
    }

    TEST_CASE("reset: no turn, and the velocity given at construction") {
        demoscene::spin s(vec3{0.6f, 0.9f, 0.4f});
        s.steer(vec2{1.0f, 1.0f}, 1.0f);
        s.advance(0.7f);
        s.reset();
        CHECK(is(s.angular_velocity(), 0.6f, 0.9f, 0.4f));
        CHECK(is(s.orientation().rotate(vec3{1.0f, 2.0f, 3.0f}), 1.0f, 2.0f, 3.0f));
    }
}
