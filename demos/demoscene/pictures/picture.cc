#include "picture.hh"
#include "../screen/display.hh"

#include <neutrino/video/image/image_loader.hh>
#include <neutrino/video/image/palette.hh>

#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace demoscene {

std::array <neutrino::color, 256> read_vga_palette(std::span <const std::uint8_t> bytes) {
    const dac_palette entries = read_dac_palette(bytes);
    std::array <neutrino::color, 256> colors{};
    for (std::size_t i = 0; i < colors.size(); ++i) {
        colors[i] = neutrino::from_vga6(entries[i].r, entries[i].g, entries[i].b);
    }
    return colors;
}

picture decode_picture(std::span <const std::uint8_t> file) {
    neutrino::image image = neutrino::load_image(file);
    if (image.format() != neutrino::pixel_format::INDEX8 || !image.has_palette()) {
        throw std::runtime_error("decode_picture: not a picture of 8-bit palette indices");
    }
    if (auto locked = image.lock(); !locked) {
        throw std::runtime_error("decode_picture: " + locked.error());
    }
    picture result;
    result.width = static_cast <int>(image.width());
    result.height = static_cast <int>(image.height());
    const auto width = static_cast <std::size_t>(result.width);
    const auto pitch = static_cast <std::size_t>(image.get_pitch());
    const std::span <const std::uint8_t> rows = image.pixels();
    result.pixels.resize(width * static_cast <std::size_t>(result.height));
    for (std::size_t y = 0; y < static_cast <std::size_t>(result.height); ++y) {
        std::memcpy(result.pixels.data() + y * width, rows.data() + y * pitch, width);
    }
    image.unlock();
    const auto colors = image.get_palette();
    for (std::size_t i = 0; i < colors.size() && i < result.palette.size(); ++i) {
        const auto c = colors.get_color(i);
        result.palette[i] = neutrino::color(c.r, c.g, c.b);
    }
    return result;
}

} // namespace demoscene
