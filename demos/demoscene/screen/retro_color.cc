#include "retro_color.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <stdexcept>
#include <vector>

namespace demoscene::retro_color {

namespace {

constexpr int cube_size = 64;

/// RETRO_Palette: a point of the colour cube, its parts' upper ends at 64 included.
struct rgb {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
};

/// RETRO_PhongIllumination: the library's float function, its double constants and its float
/// cosines (the library is C++, so a float's cos is the float one) as it mixes them.
float phong_illumination(float diffusecolor, float specularcolor, float lightcolor, float ambientcolor, float theta) {
    constexpr double k_ambient = 0.2;
    constexpr double k_diffuse = 0.9;
    constexpr double k_specular = 0.7;
    constexpr double k_attenuation = 1.0;
    constexpr int k_falloff = 150;
    float phongcolor = static_cast <float>(k_diffuse * diffusecolor * std::cos(theta));
    if (theta < std::numbers::pi / 4) {
        const double specular = std::pow(static_cast <double>(std::cos(theta * 2)), static_cast <double>(k_falloff));
        phongcolor = static_cast <float>(phongcolor + k_specular * specularcolor * specular);
    }
    phongcolor = static_cast <float>(phongcolor * (k_attenuation * lightcolor));
    phongcolor = static_cast <float>(phongcolor + ambientcolor * k_ambient * diffusecolor);
    if (phongcolor > 1.0) {
        phongcolor = 1.0f;
    } else if (phongcolor < 0.0) {
        phongcolor = 0.0f;
    }
    return phongcolor;
}

/// RETRO_Color: the lit colours and the palette the cuts choose.
struct state {
    std::vector <rgb> basecolor;
    std::array <rgb, 256> palette{};
    int palettecolors = 0;
};

/// RETRO_CreateBaseColors: each colour lit 128 ways.
std::vector <rgb> base_colors(std::span <const dac_color> colors) {
    constexpr float light = 0.83f;
    constexpr float ambient = 0.0f;
    std::vector <rgb> base;
    for (const dac_color& texcolor : colors) {
        for (int shade = 0; shade < 128; ++shade) {
            const auto incedent = static_cast <float>(
                (static_cast <float>(128 - (shade + 1)) / 128) * (std::numbers::pi / 2));
            const auto lit = [&](std::uint8_t component) {
                const float phong = phong_illumination(static_cast <float>(component / 63.0), 1.0f, light, ambient,
                                                       incedent);
                return static_cast <std::uint8_t>(63 * phong);
            };
            base.push_back(rgb{.r = lit(texcolor.r), .g = lit(texcolor.g), .b = lit(texcolor.b)});
        }
    }
    return base;
}

/// Whether @p color is in the part from @p min to @p max, each upper end not included.
bool inside(const rgb& color, const rgb& min, const rgb& max) noexcept {
    return color.r >= min.r && color.r < max.r && color.g >= min.g && color.g < max.g && color.b >= min.b &&
           color.b < max.b;
}

/// RETRO_ShrinkColorCube: the part from @p min to @p max shrunk to the lit colours in it; to
/// @p max and @p min, the other way round, where it has none.
void shrink(const state& s, rgb& min, rgb& max) {
    rgb newmin = max;
    rgb newmax = min;
    for (const rgb& color : s.basecolor) {
        if (inside(color, min, max)) {
            if (color.r < newmin.r) newmin.r = color.r;
            if (color.g < newmin.g) newmin.g = color.g;
            if (color.b < newmin.b) newmin.b = color.b;
            if (color.r >= newmax.r) newmax.r = static_cast <std::uint8_t>(color.r + 1);
            if (color.g >= newmax.g) newmax.g = static_cast <std::uint8_t>(color.g + 1);
            if (color.b >= newmax.b) newmax.b = static_cast <std::uint8_t>(color.b + 1);
        }
    }
    min = newmin;
    max = newmax;
}

enum class side { red, green, blue };

/// RETRO_DetermineDivision: the two parts the part from @p min to @p max is cut into across
/// @p longest, at one past the component where the count of its colours passes half of them.
void divide(const state& s, const rgb& min, const rgb& max, side longest, rgb& minsplit, rgb& maxsplit) {
    std::array <int, cube_size> colorcube{};
    int colors = 0;
    for (const rgb& color : s.basecolor) {
        if (inside(color, min, max)) {
            ++colors;
            const std::uint8_t component = longest == side::red ? color.r : longest == side::green ? color.g : color.b;
            ++colorcube.at(component);
        }
    }
    int mediancolor = colors / 2;
    int mediancomp = 0;
    for (int i = 0; i < cube_size; ++i) {
        mediancolor -= colorcube[static_cast <std::size_t>(i)];
        if (mediancolor <= 0) {
            mediancomp = i;
            break;
        }
    }
    mediancomp += 1;
    minsplit = max;
    maxsplit = min;
    const auto at = static_cast <std::uint8_t>(mediancomp);
    switch (longest) {
        case side::red: minsplit.r = maxsplit.r = at; break;
        case side::green: minsplit.g = maxsplit.g = at; break;
        case side::blue: minsplit.b = maxsplit.b = at; break;
    }
}

/// RETRO_ProcessColorCube: the part from @p min to @p max cut @p level more times, its parts'
/// middles added to the palette.
void process(state& s, rgb min, rgb max, int level) {
    shrink(s, min, max);
    const int deltar = max.r - min.r;
    const int deltag = max.g - min.g;
    const int deltab = max.b - min.b;
    if (level == 0) {
        // a byte each, as RETRO_Palette's, held to 63; the middle of a part with no colours,
        // its ends the other way round, still lies between them
        rgb color{.r = static_cast <std::uint8_t>(min.r + deltar / 2),
                  .g = static_cast <std::uint8_t>(min.g + deltag / 2),
                  .b = static_cast <std::uint8_t>(min.b + deltab / 2)};
        if (color.r > 63) color.r = 63;
        if (color.g > 63) color.g = 63;
        if (color.b > 63) color.b = 63;
        s.palette.at(static_cast <std::size_t>(s.palettecolors)) = color;
        ++s.palettecolors;
        return;
    }
    side longest = side::red;
    if (deltab >= deltar && deltab >= deltag) {
        longest = side::blue;
    } else if (deltar >= deltag && deltar >= deltab) {
        longest = side::red;
    } else {
        longest = side::green;
    }
    rgb minsplit;
    rgb maxsplit;
    divide(s, min, max, longest, minsplit, maxsplit);
    process(s, min, minsplit, level - 1);
    process(s, maxsplit, max, level - 1);
}

/// RETRO_ColorMatch: the palette entry nearest @p basecolor, the first of equals.
std::uint8_t color_match(const state& s, const rgb& basecolor) {
    int match = 0;
    int mindistance = 12000;
    for (int i = 0; i < 256; ++i) {
        const rgb& color = s.palette[static_cast <std::size_t>(i)];
        const int deltar = color.r - basecolor.r;
        const int deltag = color.g - basecolor.g;
        const int deltab = color.b - basecolor.b;
        const int distance = deltar * deltar + deltag * deltag + deltab * deltab;
        if (distance < mindistance) {
            mindistance = distance;
            match = i;
        }
    }
    return static_cast <std::uint8_t>(match);
}

} // namespace

std::array <dac_color, 256> unscaled(const std::array <neutrino::color, 256>& colors) {
    std::array <dac_color, 256> entries{};
    for (std::size_t i = 0; i < colors.size(); ++i) {
        const neutrino::color& c = colors[i];
        if (c.r > 63 || c.g > 63 || c.b > 63) {
            throw std::invalid_argument("unscaled: a colour component past 63");
        }
        entries[i] = dac_color(c.r, c.g, c.b);
    }
    return entries;
}

optimal_palette make_optimal_palette(std::span <const dac_color> colors) {
    if (colors.size() > 32) {
        throw std::invalid_argument("make_optimal_palette: more than the 32 colours the shade table holds");
    }
    state s;
    s.basecolor = base_colors(colors);
    process(s, rgb{.r = 0, .g = 0, .b = 0}, rgb{.r = cube_size, .g = cube_size, .b = cube_size}, 8);
    optimal_palette result;
    for (std::size_t i = 0; i < result.palette.size(); ++i) {
        const rgb& middle = s.palette[i];
        result.palette[i] = dac_color(middle.r, middle.g, middle.b);
    }
    for (std::size_t i = 0; i < s.basecolor.size(); ++i) {
        result.shadetable[i] = color_match(s, s.basecolor[i]);
    }
    return result;
}

} // namespace demoscene::retro_color
