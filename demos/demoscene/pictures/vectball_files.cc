#include "vectball_files.hh"
#include "../runtime/x86_conversion.hh"

#include <cstddef>
#include <stdexcept>

namespace demoscene::vectball {

form read_form(std::span <const std::uint8_t> file) {
    if (file.size() != 2 + 6 * ball_count || signed_word_at(file, 0) != ball_count) {
        throw std::runtime_error("vectball: a form file is not 48 balls");
    }
    form f{};
    for (std::size_t i = 0; i < f.size(); ++i) {
        f[i] = {signed_word_at(file, 2 + 6 * i), signed_word_at(file, 4 + 6 * i), signed_word_at(file, 6 + 6 * i)};
    }
    return f;
}

std::vector <std::uint8_t> read_balls(std::span <const std::uint8_t> file) {
    constexpr std::size_t record = 4 + ball_side * ball_side;
    if (file.size() != record * ball_sizes) {
        throw std::runtime_error("vectball: a ball file is not 11 bitmaps");
    }
    std::vector <std::uint8_t> pixels;
    for (std::size_t s = 0; s < ball_sizes; ++s) {
        const std::size_t at = s * record;
        if (signed_word_at(file, at) != ball_side || signed_word_at(file, at + 2) != ball_side) {
            throw std::runtime_error("vectball: a ball's bitmap is not 16x16");
        }
        pixels.insert(pixels.end(), file.begin() + static_cast <std::ptrdiff_t>(at + 4),
                      file.begin() + static_cast <std::ptrdiff_t>(at + record));
    }
    return pixels;
}

picture read_logo(std::span <const std::uint8_t> file) {
    if (file.size() < 4) {
        throw std::runtime_error("vectball: ML.BTM has no size");
    }
    const int width = signed_word_at(file, 0);
    const int height = signed_word_at(file, 2);
    if (width < 4 || height < 1 || file.size() != 4 + static_cast <std::size_t>(width * height)) {
        throw std::runtime_error("vectball: ML.BTM's pixels are not its size");
    }
    picture logo;
    logo.width = width / 4 * 4;
    logo.height = height;
    for (int y = 0; y < height; ++y) {
        const auto row = file.begin() + 4 + y * width;
        logo.pixels.insert(logo.pixels.end(), row, row + logo.width);
    }
    return logo;
}

} // namespace demoscene::vectball
