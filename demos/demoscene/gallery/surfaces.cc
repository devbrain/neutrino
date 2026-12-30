#include "surfaces.hh"

namespace demoscene {

float blinn_phong(const euler::vec3 <float>& n, const blinn_phong_params& params) noexcept {
    const euler::vec3 <float> half = params.light + euler::vec3 <float>{0.0f, 0.0f, 1.0f};
    const float lambert = euler::max(0.0f, euler::dot(n, params.light));
    const float highlight = euler::max(0.0f, euler::dot(n, half) / euler::length(half));
    return euler::saturate(params.ambient + params.diffuse * lambert
                           + params.specular * euler::pow(highlight, params.exponent));
}

floor_point floor_uv(int x, int y, const floor_params& params) noexcept {
    const float z = params.depth / static_cast <float>(y - params.horizon + 1);
    const auto dx = static_cast <float>(x - params.centre_x);
    return {euler::vec2 <float>{dx * z, z} * params.scale, z};
}

height_map::height_map()
    : m_cells(static_cast <std::size_t>(size * size), 0) {}

std::uint8_t height_map::nearest(euler::point2 <float> p) const noexcept {
    return at(static_cast <int>(euler::floor(p.x)), static_cast <int>(euler::floor(p.y)));
}

float height_map::bilinear(euler::point2 <float> p) const noexcept {
    // The coordinates wrap to [0, size]: a value just below 0 rounds up to size itself, which
    // at() reads as 0
    const float wx = euler::mod(p.x, static_cast <float>(size));
    const float wy = euler::mod(p.y, static_cast <float>(size));
    const int x0 = static_cast <int>(wx);
    const int y0 = static_cast <int>(wy);
    const float tx = wx - static_cast <float>(x0);
    const float ty = wy - static_cast <float>(y0);

    const float h0 = euler::mix(static_cast <float>(at(x0, y0)), static_cast <float>(at(x0 + 1, y0)), tx);
    const float h1 = euler::mix(static_cast <float>(at(x0, y0 + 1)), static_cast <float>(at(x0 + 1, y0 + 1)), tx);
    return euler::mix(h0, h1, ty);
}

} // namespace demoscene
