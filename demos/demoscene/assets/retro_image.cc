#include "retro_image.hh"

#include <cstddef>
#include <stdexcept>
#include <cstdint>
#include <span>

namespace demoscene {

retro_image load_retro_image(std::span <const std::uint8_t> file) {
    constexpr std::size_t header_size = 128;
    constexpr std::size_t palette_size = 768;
    if (file.size() < header_size || file[0] != 10) {
        throw std::runtime_error("load_retro_image: not a PCX file");
    }
    const auto word = [file](std::size_t at) { return file[at] + (file[at + 1] << 8); };
    retro_image image;
    image.width = word(8) - word(4) + 1;
    image.height = word(10) - word(6) + 1;
    if (image.width <= 0 || image.height <= 0) {
        throw std::runtime_error("load_retro_image: a PCX window of no pixels");
    }
    const auto size = static_cast <std::size_t>(image.width) * static_cast <std::size_t>(image.height);
    std::size_t at = header_size;
    const auto next = [file, &at]() {
        if (at >= file.size()) {
            throw std::runtime_error("load_retro_image: PCX pixels cut short");
        }
        return file[at++];
    };
    while (image.data.size() < size) {
        const std::uint8_t data = next();
        if (data < 192) {
            image.data.push_back(data);
        } else {
            const std::size_t count = data - 192u;
            const std::uint8_t value = next();
            if (count > size - image.data.size()) {
                throw std::runtime_error("load_retro_image: a PCX run past the picture's end");
            }
            image.data.insert(image.data.end(), count, value);
        }
    }
    if (file.size() < palette_size) {
        throw std::runtime_error("load_retro_image: a PCX file shorter than its palette");
    }
    const std::span <const std::uint8_t> palette = file.last(palette_size);
    for (std::size_t i = 0; i < 256; ++i) {
        image.palette[i] = retro_color::rgb{.r = palette[i * 3], .g = palette[i * 3 + 1], .b = palette[i * 3 + 2]};
    }
    return image;
}

} // namespace demoscene
