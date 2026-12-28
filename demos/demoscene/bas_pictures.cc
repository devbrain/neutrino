#include "bas_pictures.hh"

#include "BOTS_PCX.hh"

#include <neutrino/video/image/image_loader.hh>

#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <string>

namespace demoscene {

indexed_picture decode_indexed_picture(std::span <const std::uint8_t> file) {
    neutrino::image image = neutrino::load_image(file);
    if (image.format() != neutrino::pixel_format::INDEX8 || !image.has_palette()) {
        throw std::runtime_error("decode_indexed_picture: not a picture of 8-bit palette indices");
    }
    if (auto locked = image.lock(); !locked) {
        throw std::runtime_error("decode_indexed_picture: " + locked.error());
    }
    indexed_picture picture;
    picture.width = static_cast <int>(image.width());
    picture.height = static_cast <int>(image.height());
    const auto width = static_cast <std::size_t>(picture.width);
    const auto pitch = static_cast <std::size_t>(image.get_pitch());
    const std::span <const std::uint8_t> rows = image.pixels();
    picture.pixels.resize(width * static_cast <std::size_t>(picture.height));
    for (std::size_t y = 0; y < static_cast <std::size_t>(picture.height); ++y) {
        std::memcpy(picture.pixels.data() + y * width, rows.data() + y * pitch, width);
    }
    image.unlock();
    const auto colors = image.get_palette();
    for (std::size_t i = 0; i < colors.size() && i < picture.palette.size(); ++i) {
        const auto c = colors.get_color(i);
        picture.palette[i] = neutrino::color(c.r, c.g, c.b);
    }
    return picture;
}

const indexed_picture& bots_picture() {
    static const indexed_picture bots = decode_indexed_picture(assets::BOTS_PCX_data());
    return bots;
}

} // namespace demoscene
