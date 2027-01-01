#include "../gallery/effect_base.hh"
#include "../gallery/effects.hh"
#include "../geometry/fixed16.hh"
#include "../screen/palette.hh"
#include "../screen/screen_effect.hh"

#include <euler/angles/angle_ops.hh>
#include <euler/angles/degree.hh>
#include <euler/core/types.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace demoscene {

namespace {

constexpr int texture_size = 256;
constexpr int texture_colors = 16;
constexpr int shading_levels = 256 / texture_colors;
constexpr int sky_rows = 40;

/// A hash of two coordinates, for the texture's grain and tiles.
std::uint32_t hash(std::uint32_t x, std::uint32_t y) {
    std::uint32_t h = x * 73856093u ^ y * 19349663u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

/// The floor's texture, made here (the sample's is of unknown origin): 8x8 sandstone tiles of
/// 32 pixels, each its own shade, lit along its top and left and shadowed along its bottom and
/// right, with a grain, between two-pixel grout lines. Indices 2 to 15 run from dark to light
/// stone; 1 is the grout; 0, black, is the sky's.
std::array <std::uint8_t, texture_size * texture_size> make_texture() {
    std::array <std::uint8_t, texture_size * texture_size> pixels{};
    for (int y = 0; y < texture_size; ++y) {
        for (int x = 0; x < texture_size; ++x) {
            const int u = x % 32;
            const int v = y % 32;
            int index = 1;
            if (u >= 2 && v >= 2) {
                const auto tile = hash(static_cast <std::uint32_t>(x / 32), static_cast <std::uint32_t>(y / 32));
                int shade = 6 + static_cast <int>(tile % 5);
                if (u == 2 || v == 2) {
                    shade += 3;
                } else if (u == 31 || v == 31) {
                    shade -= 3;
                }
                const std::uint32_t noise = hash(static_cast <std::uint32_t>(x), static_cast <std::uint32_t>(y));
                shade += static_cast <int>(noise % 3) - 1;
                index = std::clamp(shade, 2, 15);
            }
            pixels[static_cast <std::size_t>(y * texture_size + x)] = static_cast <std::uint8_t>(index);
        }
    }
    return pixels;
}

/// The texture's 16 colours.
std::array <neutrino::color, texture_colors> texture_palette() {
    std::array <neutrino::color, texture_colors> colors{};
    colors[0] = hex_color(0x000000);
    colors[1] = hex_color(0x1e1814);
    constexpr std::array <int, 3> dark{70, 56, 44};
    constexpr std::array <int, 3> light{236, 214, 170};
    for (int i = 2; i < texture_colors; ++i) {
        const auto part = [i, &dark, &light](std::size_t k) {
            return static_cast <std::uint8_t>(dark[k] + (light[k] - dark[k]) * (i - 2) / 13);
        };
        colors[static_cast <std::size_t>(i)] = neutrino::color(part(0), part(1), part(2));
    }
    return colors;
}

/**
 * @brief A mode-7 floor: each screen row below the horizon is one distance on the plane, and
 *        its texture coordinates step evenly across it from the view's left edge to its right.
 *
 * Row y below the 40 rows of sky lies at a distance d = 100·h / (y - 40 + 1) for a camera h
 * high, so the lower the row, the nearer the plane. The row's ends are d·(sin θ, cos θ) at the
 * view's left and right angles, 60° apart about the camera's heading; the texture coordinates
 * step between them in 16.16 fixed point, shifted by the camera's position, and wrap on the
 * 256x256 texture. The palette holds the texture's 16 colours at 16 brightnesses down to black,
 * and a row is 15·(1 - (y - 40)/159)³ of them darker, so the floor fades out towards the horizon.
 * The camera circles the origin 256 away, rises and falls and turns, all on sines of the time.
 *
 * Port notes: floor by Pierre-Jean Turpeau (oldskewlish). Its texture is of unknown origin, so
 * this one is made here. It divides a row's y step by the screen's height, not its width, and a
 * row's sums can pass an int's range and wrap, as its ints do on the x86.
 */
class floor_effect final : public screen_effect {
    static constexpr int width = mode_13h_framework.size.width;
    static constexpr int height = mode_13h_framework.size.height;

public:
    floor_effect();

private:
    void frame() override;

    std::array <std::uint8_t, texture_size * texture_size> m_texture = make_texture();
};

floor_effect::floor_effect()
    : screen_effect(mode_13h_framework, frame_start::keep) {
    // RestorePalette of the texture's colours, then DarkenPaletteToBlack(0, 16, 16)
    const auto colors = texture_palette();
    for (int j = 0; j < shading_levels; ++j) {
        const float factor = static_cast <float>(shading_levels - j) / static_cast <float>(shading_levels);
        for (int i = 0; i < texture_colors; ++i) {
            const neutrino::color& c = colors[static_cast <std::size_t>(i)];
            const auto darken = [factor](std::uint8_t v) {
                return static_cast <std::uint8_t>(static_cast <float>(v) * factor);
            };
            screen().set_palette_color(i + texture_colors * j,
                                       j == 0 ? c : neutrino::color(darken(c.r), darken(c.g), darken(c.b)));
        }
    }
}

void floor_effect::frame() {
    const std::uint32_t milliseconds = milliseconds_since_start(time());
    const auto seconds = static_cast <float>(static_cast <double>(static_cast <float>(milliseconds)) * 0.001);
    const double t = static_cast <double>(seconds);
    const auto camera_x = static_cast <int>(256 * std::cos(t));
    const auto camera_y = static_cast <int>(256 * std::sin(t));
    const auto camera_height = static_cast <int>(150 + 100 * std::sin(t * 0.5) * std::sin(t * 1.25));
    const auto camera_heading = static_cast <float>(
        euler::constants <double>::pi * std::sin(static_cast <double>(seconds * 0.25f)) * std::sin(t * 0.15));
    constexpr double field_of_view = euler::to_radians(euler::degree <double>(60)).value();
    const auto angle_left = static_cast <float>(static_cast <double>(camera_heading) - field_of_view / 2);
    const auto angle_right = static_cast <float>(static_cast <double>(camera_heading) + field_of_view / 2);
    const float rendering_height_inv = 1.0f / static_cast <float>(height - sky_rows - 1);
    const auto to_fixed = [](double v) { return to_fixed16(static_cast <float>(v)); };

    const auto pixels = screen().pixels();
    std::size_t to = static_cast <std::size_t>(sky_rows) * width;
    for (int y = sky_rows; y < height; ++y) {
        const int ray_length = 100 * camera_height / (y - sky_rows + 1);
        const auto height_ratio =
            static_cast <float>(1.0 - static_cast <double>(static_cast <float>(y - sky_rows) * rendering_height_inv));
        int shading_level = static_cast <int>(static_cast <float>(shading_levels - 1) *
                                              (height_ratio * height_ratio * height_ratio));
        shading_level *= texture_colors;
        const fixed16 start_x = to_fixed(ray_length * std::sin(static_cast <double>(angle_left)));
        const fixed16 start_y = to_fixed(ray_length * std::cos(static_cast <double>(angle_left)));
        const fixed16 end_x = to_fixed(ray_length * std::sin(static_cast <double>(angle_right)));
        const fixed16 end_y = to_fixed(ray_length * std::cos(static_cast <double>(angle_right)));
        // as the sample steps: the y step over the screen's height
        const fixed16 add_x = (end_x - start_x) / width;
        const fixed16 add_y = (end_y - start_y) / height;
        // a row runs 320 steps of a step over 200, so its sum can pass an int's range: it wraps, as
        // the sample's ints do on x86
        fixed16 tex_x = start_x;
        fixed16 tex_y = start_y;
        for (int i = 0; i < width; ++i) {
            const int texel_x = tex_x.truncated() + camera_x;
            const int texel_y = tex_y.truncated() + camera_y;
            const int texel = m_texture[static_cast <std::size_t>((texel_x & 0xFF) + ((texel_y & 0xFF) << 8))];
            pixels[to++] = static_cast <std::uint8_t>(texel + shading_level);
            tex_x += add_x;
            tex_y += add_y;
        }
    }
    std::fill_n(pixels.begin(), sky_rows * width, std::uint8_t{0});
}

const registration card{{
    .number = 55,
    .name = "Mode-7 Floor",
    .summary = "A perspective floor under a flying camera",
    .original_file = "floor (oldskewlish)",
    .author = "Pierre-Jean Turpeau",
    .math_formula = "d = 100·h / (y - 40 + 1), (u, v) = d·(sin θ, cos θ) + c, shade = 15·(1 - (y - 40)/159)³",
    .description = "A floor plane in perspective, a row at a time, under a camera that circles, bobs and turns, "
                   "fading into the distance through 16 darker copies of its 16 colours.",
    .controls_hint = "",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <floor_effect>();
    }}};

} // namespace

} // namespace demoscene
