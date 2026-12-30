#include "spin.hh"

#include <euler/angles/radian.hh>
#include <euler/math/basic.hh>
#include <euler/quaternion/quaternion_ops.hh>
#include <euler/vector/vector_ops.hh>

namespace demoscene {

spin::spin(euler::vec3 <float> angular_velocity) noexcept
    : m_initial_velocity(angular_velocity), m_velocity(angular_velocity) {}

void spin::steer(euler::vec2 <float> arrows, float delta) noexcept {
    const euler::vec3 <float> about_axes{arrows.y(), arrows.x(), 0.0f};
    m_velocity = euler::clamp(m_velocity + about_axes * (steer_rate * delta), -max_speed, max_speed);
}

void spin::advance(float delta) noexcept {
    const float speed = m_velocity.length();
    if (speed > 1e-4f) {
        const euler::vec3 <float> axis = m_velocity.normalized();
        const euler::radian <float> angle = euler::radian <float>(speed * delta);
        const euler::quaternion <float> turn = euler::quaternion <float>::from_axis_angle(axis, angle);
        m_orientation = (turn * m_orientation).normalized();
    }
}

void spin::reset() noexcept {
    m_velocity = m_initial_velocity;
    m_orientation = euler::quaternion <float>::identity();
}

} // namespace demoscene
