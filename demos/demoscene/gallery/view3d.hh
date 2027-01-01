#pragma once

#include "../screen/display.hh"

#include <euler/coordinates/point2.hh>
#include <euler/vector/vector.hh>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

/**
 * The own effects' 3D views: points projected onto the screen, faces drawn from the back to the
 * front, a face's normal and the side of it the viewer sees.
 */
namespace demoscene {

/// How view-space points reach the screen: centre + (x, y) * focal / (z + camera), z away from
/// the viewer and y down.
struct perspective_params {
    euler::point2 <float> centre = screen_centre;
    float focal = 1.0f;      ///< pixels a unit at depth 1: the effects' zoom
    float camera = 0.0f;     ///< added to z: the camera's distance from the origin
    float min_depth = 1.0f;  ///< points at a smaller depth are not projected
};

/// A projected point, and focal / depth there: what a size at that depth is scaled by.
struct projected_point {
    euler::point2 <float> position;
    float scale;
};

/// @p p on the screen, or nothing when its depth z + camera is below min_depth. The point is
/// centre + (x, y) * scale with scale = focal / depth, in that order, so a pixel's column is
/// the floor of position.x.
[[nodiscard]] std::optional <projected_point> perspective(const euler::vec3 <float>& p,
                                                          const perspective_params& params) noexcept;

/// The indices of @p depths from the largest depth to the smallest, in the order std::sort gives
/// them: a painter's order for depths that grow away from the viewer.
[[nodiscard]] std::vector <std::size_t> back_to_front(std::span <const float> depths);

/// The unit normal of the triangle @p a, @p b, @p c: (b - a) × (c - a) over its length, so it
/// points to the side from which the corners run counterclockwise in a right-handed frame. The
/// corners are not on one line.
[[nodiscard]] euler::vec3 <float> face_normal(const euler::vec3 <float>& a, const euler::vec3 <float>& b,
                                              const euler::vec3 <float>& c);

/// Whether the screen triangle @p a, @p b, @p c runs clockwise as the screen shows it, y down:
/// (b - a) × (c - a) above 0, a face the viewer sees from the front. A triangle of no area
/// faces away.
[[nodiscard]] bool faces_viewer(euler::point2 <float> a, euler::point2 <float> b, euler::point2 <float> c) noexcept;

} // namespace demoscene
