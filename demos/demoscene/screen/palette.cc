#include "palette.hh"

#include <neutrino/video/image/palette_builder.hh>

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
    std::vector <neutrino::color> colors;
    colors.reserve(static_cast <std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        const float k = static_cast <float>(i) / static_cast <float>(count);
        const auto part = [k](int a, int b) {
            return static_cast <std::uint8_t>((static_cast <float>(a) + static_cast <float>(b - a) * k) * 4);
        };
        colors.emplace_back(part(from.r, to.r), part(from.g, to.g), part(from.b, to.b));
    }
    return colors;
}

neutrino::palette grey_palette() {
    neutrino::palette_builder greys(256);
    greys.ramp(0, 255, neutrino::color(0, 0, 0), neutrino::color(255, 255, 255));
    return std::move(greys).build();
}

} // namespace demoscene
