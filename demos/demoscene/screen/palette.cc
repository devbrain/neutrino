#include "palette.hh"

#include <neutrino/video/image/palette_builder.hh>

#include <euler/coordinates/point3.hh>
#include <euler/coordinates/point_ops.hh>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

namespace demoscene {

std::vector <neutrino::color> retro_gradient(int count, dac_color from, dac_color to) {
    if (count < 0) {
        throw std::invalid_argument("retro_gradient: a count of " + std::to_string(count));
    }
    const euler::point3f first(from.r, from.g, from.b);
    const euler::point3f last(to.r, to.g, to.b);
    const auto part = [](float value) { return static_cast <std::uint8_t>(value * 4); };
    std::vector <neutrino::color> colors;
    colors.reserve(static_cast <std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        const euler::point3f c = euler::lerp(first, last, static_cast <float>(i) / static_cast <float>(count));
        colors.emplace_back(part(c.x), part(c.y), part(c.z));
    }
    return colors;
}

neutrino::palette grey_palette() {
    neutrino::palette_builder greys(256);
    greys.ramp(0, 255, neutrino::color(0, 0, 0), neutrino::color(255, 255, 255));
    return std::move(greys).build();
}

} // namespace demoscene
