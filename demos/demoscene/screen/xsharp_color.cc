#include "xsharp_color.hh"

#include <algorithm>
#include <cstddef>

namespace demoscene {

namespace {

// INITPAL.C's gamma-corrected levels: four for the mixes, 64 for each pure primary
constexpr std::array <std::uint8_t, 4> gamma_4_levels{0, 39, 53, 63};
constexpr std::array <std::uint8_t, 64> gamma_64_levels{
    0,  10, 14, 17, 19, 21, 23, 24, 26, 27, 28, 29, 31, 32, 33, 34, 35, 36, 37, 37, 38, 39,
    40, 41, 41, 42, 43, 44, 44, 45, 46, 46, 47, 48, 48, 49, 49, 50, 51, 51, 52, 52, 53, 53,
    54, 54, 55, 55, 56, 56, 57, 57, 58, 58, 59, 59, 60, 60, 61, 61, 62, 62, 63, 63};

} // namespace

std::uint8_t xsharp_color_index(const xsharp_color& c) noexcept {
    if (c.red == 0) {
        if (c.green == 0) {
            return static_cast <std::uint8_t>(192 + (c.blue >> 2));
        }
        if (c.blue == 0) {
            return static_cast <std::uint8_t>(128 + (c.green >> 2));
        }
    } else if (c.green == 0 && c.blue == 0) {
        return static_cast <std::uint8_t>(64 + (c.red >> 2));
    }
    return static_cast <std::uint8_t>(((c.red & 0xc0) >> 2) | ((c.green & 0xc0) >> 4) | ((c.blue & 0xc0) >> 6));
}

xsharp_color xsharp_lit(const xsharp_color& c, const xsharp_intensity& by) noexcept {
    const auto component = [](std::uint8_t value, std::int32_t times) {
        return static_cast <std::uint8_t>(std::min(fixed_multiply_rounded(value, times), 255));
    };
    return {component(c.red, by.red), component(c.green, by.green), component(c.blue, by.blue)};
}

std::array <dac_color, 256> xsharp_palette() noexcept {
    std::array <dac_color, 256> palette{};
    for (std::size_t r = 0; r < gamma_4_levels.size(); ++r) {
        for (std::size_t g = 0; g < gamma_4_levels.size(); ++g) {
            for (std::size_t b = 0; b < gamma_4_levels.size(); ++b) {
                palette[(r << 4) + (g << 2) + b] = dac_color(gamma_4_levels[r], gamma_4_levels[g], gamma_4_levels[b]);
            }
        }
    }
    for (std::size_t i = 0; i < gamma_64_levels.size(); ++i) {
        const int level = gamma_64_levels[i];
        palette[64 + i] = dac_color(level, 0, 0);
        palette[128 + i] = dac_color(0, level, 0);
        palette[192 + i] = dac_color(0, 0, level);
    }
    return palette;
}

} // namespace demoscene
