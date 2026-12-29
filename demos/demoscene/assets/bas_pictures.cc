#include "bas_pictures.hh"

#include "BOTS_PCX.hh"
#include "EXPLORER_INC.hh"
#include "GFXFX2_CEL.hh"
#include "GFXFX2_PCX.hh"

#include <neutrino/video/image/image_loader.hh>
#include <neutrino/video/image/palette.hh>

#include <cctype>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <string>
#include <string_view>
#include <cstdint>
#include <span>
#include <vector>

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

indexed_picture decode_cel(std::span <const std::uint8_t> file) {
    constexpr std::size_t header = 32;
    constexpr std::size_t palette = 768;
    if (file.size() < header + palette) {
        throw std::runtime_error("decode_cel: shorter than a CEL's header and palette");
    }
    const auto word = [&](std::size_t at) { return static_cast <unsigned>(file[at] | file[at + 1] << 8); };
    const std::size_t size = word(12) | static_cast <std::size_t>(word(14)) << 16;
    indexed_picture picture;
    picture.width = static_cast <int>(word(2));
    picture.height = static_cast <int>(word(4));
    if (word(0) != 0x9119 || file[10] != 8 || file[11] != 0 ||
        size != static_cast <std::size_t>(picture.width) * static_cast <std::size_t>(picture.height) ||
        file.size() < header + palette + size) {
        throw std::runtime_error("decode_cel: not an uncompressed CEL of 8 bits a pixel");
    }
    for (std::size_t i = 0; i < picture.palette.size(); ++i) {
        const std::uint8_t* c = &file[header + 3 * i];
        picture.palette[i] = neutrino::from_vga6(c[0], c[1], c[2]);
    }
    picture.pixels.assign(file.begin() + static_cast <std::ptrdiff_t>(header + palette),
                          file.begin() + static_cast <std::ptrdiff_t>(header + palette + size));
    return picture;
}

std::vector <std::uint8_t> pascal_bytes(std::span <const std::uint8_t> source, std::string_view name) {
    const std::string_view text(reinterpret_cast <const char*>(source.data()), source.size());
    const auto identifier = [](char c) { return std::isalnum(static_cast <unsigned char>(c)) != 0 || c == '_'; };
    const auto fail = [name](const char* what) {
        return std::runtime_error("pascal_bytes: " + std::string(name) + ": " + what);
    };
    // the name, a word on its own, then a colon
    std::size_t at = 0;
    for (;; ++at) {
        at = text.find(name, at);
        if (at == std::string_view::npos) {
            throw fail("no such constant");
        }
        const std::size_t end = at + name.size();
        const std::size_t colon = text.find_first_not_of(" \t\r\n", end);
        if ((at == 0 || !identifier(text[at - 1])) && colon != std::string_view::npos && text[colon] == ':') {
            at = colon;
            break;
        }
    }
    at = text.find('=', at);
    at = at == std::string_view::npos ? at : text.find('(', at);
    if (at == std::string_view::npos) {
        throw fail("no list of values");
    }
    std::vector <std::uint8_t> values;
    bool value_next = true;
    for (++at; at < text.size(); ++at) {
        const char c = text[at];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        if (c == '{') {
            at = text.find('}', at);
            if (at == std::string_view::npos) {
                break;
            }
            continue;
        }
        if (c == ')' && !value_next) {
            return values;
        }
        if (c == ',' && !value_next) {
            value_next = true;
            continue;
        }
        const bool hex = c == '$';
        const std::size_t first = hex ? at + 1 : at;
        std::size_t last = first;
        unsigned value = 0;
        for (; last < text.size() && std::isxdigit(static_cast <unsigned char>(text[last])) != 0; ++last) {
            const auto digit = static_cast <unsigned char>(text[last]);
            if (!hex && std::isdigit(digit) == 0) {
                break;
            }
            value = value * (hex ? 16u : 10u) +
                    static_cast <unsigned>(std::isdigit(digit) != 0 ? digit - '0' : std::tolower(digit) - 'a' + 10);
            if (value > 255) {
                throw fail("a value past 255");
            }
        }
        if (!value_next || last == first) {
            throw fail("something other than bytes and commas in the list");
        }
        values.push_back(static_cast <std::uint8_t>(value));
        value_next = false;
        at = last - 1;
    }
    throw fail("the list does not end");
}

const indexed_picture& bots_picture() {
    static const indexed_picture bots = decode_indexed_picture(assets::BOTS_PCX_data());
    return bots;
}

const indexed_picture& gfxfx2_logo() {
    static const indexed_picture logo = decode_cel(assets::GFXFX2_CEL_data());
    return logo;
}

const indexed_picture& gfxfx2_picture() {
    static const indexed_picture picture = decode_indexed_picture(assets::GFXFX2_PCX_data());
    return picture;
}

const indexed_picture& explorer_logo() {
    static const indexed_picture logo = [] {
        indexed_picture picture;
        picture.width = 157;
        picture.height = 41;
        picture.pixels = pascal_bytes(assets::EXPLORER_INC_data(), "pic");
        const std::vector <std::uint8_t> pal = pascal_bytes(assets::EXPLORER_INC_data(), "pal");
        if (picture.pixels.size() != 157 * 41 || pal.size() != 768) {
            throw std::runtime_error("explorer_logo: EXPLORER.INC's pic is not 157x41, or its pal not 256 colours");
        }
        for (std::size_t i = 0; i < picture.palette.size(); ++i) {
            picture.palette[i] = neutrino::from_vga6(pal[3 * i], pal[3 * i + 1], pal[3 * i + 2]);
        }
        return picture;
    }();
    return logo;
}

} // namespace demoscene
