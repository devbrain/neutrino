#include "mix_bars.hh"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

namespace demoscene {

void draw_mix_bars(std::span <std::uint8_t> table, std::span <const int, 256> tops, std::span <int> places,
                   const mix_bars_params& params) {
    const auto half = static_cast <std::size_t>(params.half);
    for (std::size_t n = 0; n < places.size(); ++n) {
        if (places[n] < 0 || places[n] > 255) {
            throw std::out_of_range("draw_mix_bars: a place past the sine's");
        }
        const std::size_t top = n % 3 + 3 * static_cast <std::size_t>(tops[static_cast <std::size_t>(places[n])]);
        if (top + 3 * (2 * half - 1) >= table.size()) {
            throw std::out_of_range("draw_mix_bars: a bar past the table's end");
        }
        for (std::size_t i = 0; i < half; ++i) {
            table[top + 3 * i] = static_cast <std::uint8_t>(params.rise * static_cast <int>(i));
        }
        for (std::size_t i = 0; i < half; ++i) {
            table[top + 3 * half + 3 * i] = static_cast <std::uint8_t>(63 - params.rise * static_cast <int>(i));
        }
        places[n] = 1 + places[n] % 255;
    }
}

void show_mix_table(std::span <const std::uint8_t> table, std::span <dac_color> lines) noexcept {
    const std::size_t count = std::min(lines.size(), table.size() / 3);
    for (std::size_t l = 0; l < count; ++l) {
        lines[l] = dac_color(table[3 * l], table[3 * l + 1], table[3 * l + 2]);
    }
}

} // namespace demoscene
