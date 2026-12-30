#include "view3d.hh"

#include <euler/coordinates/point_ops.hh>
#include <euler/vector/vector_ops.hh>

#include <algorithm>
#include <numeric>

namespace demoscene {

std::optional <projected_point> perspective(const euler::vec3 <float>& p, const perspective_params& params) noexcept {
    const float depth = p.z() + params.camera;
    if (depth < params.min_depth) {
        return std::nullopt;
    }
    const float scale = params.focal / depth;
    return projected_point{params.centre + euler::vec2 <float>{p.x(), p.y()} * scale, scale};
}

std::vector <std::size_t> back_to_front(std::span <const float> depths) {
    std::vector <std::size_t> order(depths.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::sort(order.begin(), order.end(), [depths](std::size_t a, std::size_t b) {
        return depths[a] > depths[b];
    });
    return order;
}

euler::vec3 <float> face_normal(const euler::vec3 <float>& a, const euler::vec3 <float>& b,
                                const euler::vec3 <float>& c) {
    return euler::cross(b - a, c - a).normalized();
}

bool faces_viewer(euler::point2 <float> a, euler::point2 <float> b, euler::point2 <float> c) noexcept {
    return euler::cross(b - a, c - a) > 0.0f;
}

} // namespace demoscene
