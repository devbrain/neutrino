#include "retro_gfx.hh"

#include <algorithm>
#include <array>
#include <cstddef>

namespace demoscene::retro_gfx {

void draw_fire_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color,
                    std::uint8_t intensity, retro_random& random) {
    const int sdx = x2 - x1 < 0 ? -1 : 1;
    const int sdy = y2 - y1 < 0 ? -1 : 1;
    const int dx = sdx * (x2 - x1) + 1;
    const int dy = sdy * (y2 - y1) + 1;
    int px = x1;
    int py = y1;
    const auto plot = [&] {
        if (px >= 0 && px < width && py >= 0 && py < height) {
            buffer[static_cast <std::size_t>(py * width + px)] =
                static_cast <std::uint8_t>(color + random.below(intensity));
        }
    };
    if (dx >= dy) {
        int y = 0;
        for (int x = 0; x < dx; ++x) {
            plot();
            y += dy;
            if (y >= dx) {
                y -= dx;
                py += sdy;
            }
            px += sdx;
        }
    } else {
        int x = 0;
        for (int y = 0; y < dy; ++y) {
            plot();
            x += dx;
            if (x >= dy) {
                x -= dy;
                px += sdx;
            }
            py += sdy;
        }
    }
}

void blur_8(std::span <std::uint8_t> buffer, int decay) {
    static constexpr std::array <std::array <int, 2>, 8> pattern{{
        {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}, {-1, 2}, {0, 2}, {1, 2}}};
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int color = 0;
            for (const auto& [ox, oy] : pattern) {
                const int sx = std::clamp(x + ox, 0, width - 1);
                const int sy = std::clamp(y + oy, 0, height - 1);
                color += buffer[static_cast <std::size_t>(sy * width + sx)];
            }
            color /= static_cast <int>(pattern.size());
            if (color > decay) {
                color -= decay;
            }
            buffer[static_cast <std::size_t>(y * width + x)] = static_cast <std::uint8_t>(color);
        }
    }
}

} // namespace demoscene::retro_gfx
