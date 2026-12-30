#pragma once

#include <euler/quaternion/quaternion.hh>
#include <euler/vector/vector.hh>

namespace demoscene {

/**
 * @brief An orientation that an angular velocity turns each step, the velocity steered by the
 *        arrows.
 *
 * The velocity is in radians a second about x, y and z. Its axis is the turn's axis and its
 * length the turn's speed; a velocity of length 1e-4 or less does not turn.
 */
class spin {
public:
    /// Radians a second the arrows add to the velocity for each second they are held.
    static constexpr float steer_rate = 2.0f;
    /// Steering keeps each component of the velocity within -max_speed to max_speed.
    static constexpr float max_speed = 8.0f;

    /// No turn yet, and @p angular_velocity.
    explicit spin(euler::vec3 <float> angular_velocity) noexcept;

    /// Adds steer_rate * @p delta of @p arrows to the velocity, arrows.x about y and arrows.y
    /// about x, and keeps each component within max_speed.
    void steer(euler::vec2 <float> arrows, float delta) noexcept;
    /// Turns the orientation by the velocity over @p delta seconds, about the velocity's axis.
    void advance(float delta) noexcept;
    /// No turn, and the velocity given at construction.
    void reset() noexcept;

    [[nodiscard]] const euler::quaternion <float>& orientation() const noexcept { return m_orientation; }
    [[nodiscard]] const euler::vec3 <float>& angular_velocity() const noexcept { return m_velocity; }

private:
    euler::vec3 <float> m_initial_velocity;
    euler::vec3 <float> m_velocity;
    euler::quaternion <float> m_orientation = euler::quaternion <float>::identity();
};

} // namespace demoscene
