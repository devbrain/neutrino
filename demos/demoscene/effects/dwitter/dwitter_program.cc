#include "dwitter_program.hh"
#include "../../oldskewlish_gfx.hh"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <span>
#include <cstdint>

namespace demoscene {

dwitter_program::dwitter_program()
    : screen_effect(oldskewlish_x86, frame_start::clear) {
    const auto greys = oldskewlish_gfx::linear_gradient(0, 0, 255, 0xFFFFFF);
    for (std::size_t index = 0; index < greys.size(); ++index) {
        screen().set_palette_color(static_cast <int>(index), oldskewlish_gfx::to_color(greys[index]));
    }
}

void dwitter_program::fill_rect(float left, float top, float across, float down) {
    const float scale = static_cast <float>(width) / static_cast <float>(c.width);
    left *= scale;
    top *= scale;
    across *= scale;
    down *= scale;
    const std::span <std::uint8_t> pixels = screen().pixels();
    if (across < 1 && down < 1) {
        // SetPixel_c
        const int px = to_int(left);
        const int py = to_int(top);
        if (px >= 0 && py >= 0 && px < width && py < height) {
            pixels[static_cast <std::size_t>(px + py * width)] = fill_style;
        }
        return;
    }
    across = across < 1 ? 1 : across;
    down = down < 1 ? 1 : down;
    // DrawRectangle_c, from its corners' ints: rows y1 to y2 - 1, columns x1 to x2 - 1, the
    // right and bottom held to the screen's last column and row
    int x1 = to_int(left);
    int y1 = to_int(top);
    int x2 = to_int(left + across);
    int y2 = to_int(top + down);
    if (x2 < x1) {
        std::swap(x1, x2);
    }
    if (y2 < y1) {
        std::swap(y1, y2);
    }
    if (x1 >= width || x2 < 0) {
        return;
    }
    x1 = std::max(x1, 0);
    x2 = std::min(x2, width - 1);
    if (y1 >= height || y2 < 0) {
        return;
    }
    y1 = std::max(y1, 0);
    y2 = std::min(y2, height - 1);
    for (int row = y1; row < y2; ++row) {
        std::memset(pixels.data() + row * width + x1, fill_style, static_cast <std::size_t>(x2 - x1));
    }
}

void dwitter_program::frame() {
    dweet(static_cast <float>(oldskewlish_milliseconds(time()) * 0.001));
}

} // namespace demoscene
