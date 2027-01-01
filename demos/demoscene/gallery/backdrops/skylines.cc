#include "skylines.hh"

#include "../pixels.hh"
#include "../../screen/display.hh"

#include <neutrino/geometry_types.hh>

#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>

namespace demoscene {

void draw_skyline(skyline which, std::span <std::uint8_t> picture) {
    if (picture.size() != static_cast <std::size_t>(screen_width) * static_cast <std::size_t>(skyline_height)) {
        throw std::invalid_argument("draw_skyline: the picture is not screen_width by skyline_height entries");
    }
    constexpr int w = screen_width;
    constexpr int h = skyline_height;
    const pixel_rows rows(picture, w);

    if (which == skyline::city_at_night) {
        fill_rows(rows, 0, h, [](int y) {
            return static_cast <std::uint8_t>(euler::clamp((y * 25) / h + 5, 5, 30));
        });

        // A moon of four pixels, and 40 stars
        picture[18 * w + 260] = 50;
        picture[18 * w + 261] = 55;
        picture[19 * w + 260] = 55;
        picture[19 * w + 261] = 60;

        for (int i = 0; i < 40; ++i) {
            const int sx = (i * 79 + 17) % w;
            const int sy = (i * 43 + 7) % (h - 35);
            picture[sy * w + sx] = 45;
        }

        // Towers
        struct building { int x, width, height; std::uint8_t col; };
        const std::array <building, 16> towers = {{
            {0, 25, 45, 35}, {20, 22, 60, 38}, {38, 28, 75, 40}, {62, 18, 50, 36},
            {76, 32, 85, 42}, {104, 24, 65, 39}, {124, 30, 92, 44}, {150, 22, 55, 37},
            {168, 35, 80, 41}, {198, 26, 68, 39}, {220, 32, 88, 43}, {248, 20, 58, 38},
            {264, 30, 72, 40}, {290, 24, 62, 38}, {308, 20, 48, 36}, {318, 15, 40, 35}
        }};

        for (const auto& b : towers) {
            const int top_y = h - b.height;
            shade_pixels(rows, neutrino::rect{b.x, top_y, b.width, h - top_y}, [&](int x, int y) -> std::uint8_t {
                std::uint8_t pixel_col = b.col;
                // Windows of 2 by 2 pixels, most of their pixels lit
                if (y > top_y + 4 && y < h - 4) {
                    if ((x % 4 == 1 || x % 4 == 2) && (y % 5 == 1 || y % 5 == 2)) {
                        if (((x * 13 + y * 7) % 5) != 0) {
                            pixel_col = 63;
                        }
                    }
                }
                return pixel_col;
            });
            // An antenna on top, its tip a beacon
            const int ant_x = b.x + b.width / 2;
            for (int y = euler::max(0, top_y - 8); y < top_y; ++y) {
                if (ant_x < w) picture[y * w + ant_x] = 55;
            }
            if (top_y >= 8 && ant_x < w) picture[(top_y - 8) * w + ant_x] = 62;
        }
    } else if (which == skyline::mountains_under_a_sun) {
        fill_rows(rows, 0, h, [](int y) {
            const float t = static_cast <float>(y) / static_cast <float>(h);
            return static_cast <std::uint8_t>(10 + t * 45.0f);
        });

        // The sun
        shade_pixels(rows, neutrino::rect{135, 35, 50, 50}, [](int x, int y) -> std::optional <std::uint8_t> {
            if (euler::length_squared(euler::vec2i{x - 160, y - 60}) < 20 * 20) {
                return std::uint8_t{63};
            }
            return std::nullopt;
        });

        // Two ranges, each two sines summed, the nearer one darker
        for (int x = 0; x < w; ++x) {
            const float fx = static_cast <float>(x);
            const int m1 = 50 + static_cast <int>(euler::sin(fx * 0.02f) * 20.0f + euler::sin(fx * 0.05f) * 12.0f);
            const int m2 =
                65 + static_cast <int>(euler::sin(fx * 0.035f + 1.2f) * 16.0f + euler::sin(fx * 0.08f) * 8.0f);

            for (int y = m1; y < h; ++y) picture[y * w + x] = 32;
            for (int y = m2; y < h; ++y) picture[y * w + x] = 22;
        }
    } else { // A block and a spire
        fill_rows(rows, 0, h, [](int y) {
            return static_cast <std::uint8_t>(5 + (y * 20) / h);
        });
        // The block
        shade_pixels(rows, neutrino::rect{140, 20, 40, 45}, [](int, int) -> std::uint8_t {
            return 45;
        });
        // The spire
        for (int y = 5; y < 80; ++y) {
            picture[y * w + 160] = 60;
            if (y > 40) {
                picture[y * w + 159] = 55;
                picture[y * w + 161] = 55;
            }
        }
    }
}

} // namespace demoscene
