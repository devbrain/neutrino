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

void fill_fractal(height_map& map, std::uint8_t corner, float roughness, float decay,
                  const std::function <float()>& random) {
    const auto displaced = [&](int a, int b, int c, int d) {
        const float mean = static_cast <float>(a + b + c + d) * 0.25f;
        return static_cast <std::uint8_t>(euler::clamp(mean + (random() - 0.5f) * roughness, 0.0f, 255.0f));
    };
    map.at(0, 0) = corner;
    for (int step = height_map::size; step > 1; step /= 2) {
        const int half = step / 2;
        // The middles of the squares
        for (int y = half; y < height_map::size; y += step) {
            for (int x = half; x < height_map::size; x += step) {
                map.at(x, y) = displaced(map.at(x - half, y - half), map.at(x + half, y - half),
                                         map.at(x - half, y + half), map.at(x + half, y + half));
            }
        }
        // The middles of their edges
        for (int y = 0; y < height_map::size; y += half) {
            for (int x = (y + half) % step; x < height_map::size; x += step) {
                map.at(x, y) = displaced(map.at(x, y - half), map.at(x, y + half), map.at(x - half, y),
                                         map.at(x + half, y));
            }
        }
        roughness *= decay;
    }
}

} // namespace demoscene
