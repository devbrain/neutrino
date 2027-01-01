#include "aardvark_picture.hh"
#include "../runtime/x86_conversion.hh"

#include "KEWLAARD_PAL.hh"
#include "KEWLAARD_SPR.hh"

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace demoscene {

const picture& aardvark_picture() {
    static const picture aardvark = [] {
        const std::span <const std::uint8_t> sprite = assets::KEWLAARD_SPR_data();
        const std::span <const std::uint8_t> pal = assets::KEWLAARD_PAL_data();
        if (sprite.size() < 4) {
            throw std::runtime_error("aardvark_picture: KEWLAARD.SPR has no size");
        }
        picture aardvark;
        aardvark.width = word_at(sprite, 0) + 1;
        aardvark.height = word_at(sprite, 2) + 1;
        if (sprite.size() != 4 + static_cast <std::size_t>(aardvark.width * aardvark.height)) {
            throw std::runtime_error("aardvark_picture: KEWLAARD.SPR's pixels are not its size");
        }
        aardvark.pixels.assign(sprite.begin() + 4, sprite.end());
        aardvark.palette = read_vga_palette(pal);
        return aardvark;
    }();
    return aardvark;
}

} // namespace demoscene
