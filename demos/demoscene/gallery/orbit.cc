#include "orbit.hh"

#include <euler/math/trigonometry.hh>

namespace demoscene {

float orbit(float t, const orbit_axis& axis) noexcept {
    const float angle = axis.rate * t + axis.phase;
    return axis.centre + axis.amplitude * (axis.shape == wave::sine ? euler::sin(angle) : euler::cos(angle));
}

euler::point2 <float> orbit(float t, const orbit_params& path) noexcept {
    return {orbit(t, path.x), orbit(t, path.y)};
}

} // namespace demoscene
