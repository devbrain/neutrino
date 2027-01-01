#include "texture_maps.hh"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

namespace demoscene {

namespace {

constexpr std::size_t map_bytes = 65536;
constexpr std::size_t row_bytes = 256;
constexpr std::uint8_t texture_base = 118;      // the texture's values, 118 to 127 in the file
constexpr std::size_t environment_bytes = 32768;

} // namespace

std::vector <std::uint8_t> read_texture_4096(std::span <const std::uint8_t> file) {
    if (file.size() < 4096) {
        throw std::runtime_error("read_texture_4096: TEXTURE.002 is short");
    }
    std::vector <std::uint8_t> map(map_bytes);
    const std::size_t last = file.size() - 1;
    std::size_t c = 1;
    std::size_t read = 0;
    for (std::size_t row = 0; row < 256; row += 4) {
        for (std::size_t column = 0; c < last && column <= 127; column += 2, c += 2) {
            const auto texel = static_cast <std::uint8_t>(file[read++] - texture_base);
            map[row * row_bytes + column] = texel;
            map[row * row_bytes + column + 1] = texel;
        }
        for (std::size_t from = row; from <= row + 4; ++from) {
            std::copy_n(map.begin() + static_cast <std::ptrdiff_t>(from % 256 * row_bytes), 128,
                        map.begin() + static_cast <std::ptrdiff_t>((from + 1) % 256 * row_bytes));
        }
    }
    return map;
}

std::vector <std::uint8_t> read_environment_128x256(std::span <const std::uint8_t> file) {
    if (file.size() != environment_bytes) {
        throw std::runtime_error("read_environment_128x256: 128X256.RAW is not 32768 bytes");
    }
    std::vector <std::uint8_t> map(map_bytes);
    std::ranges::copy(file, map.begin());
    return map;
}

} // namespace demoscene
