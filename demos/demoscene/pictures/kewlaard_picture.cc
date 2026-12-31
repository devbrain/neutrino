#include "kewlaard_picture.hh"

#include "KEWLAARD_PAL.hh"
#include "KEWLAARD_SPR.hh"

#include <neutrino/video/image/palette.hh>

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace demoscene {

const picture& kewlaard_picture() {
    static const picture kewlaard = [] {
        const std::span <const std::uint8_t> sprite = assets::KEWLAARD_SPR_data();
        const std::span <const std::uint8_t> pal = assets::KEWLAARD_PAL_data();
        if (sprite.size() < 4 || pal.size() != 768) {
            throw std::runtime_error("kewlaard_picture: KEWLAARD.SPR has no size, or KEWLAARD.PAL not 256 colours");
        }
        picture aardvark;
        aardvark.width = (sprite[0] | sprite[1] << 8) + 1;
        aardvark.height = (sprite[2] | sprite[3] << 8) + 1;
        if (sprite.size() != 4 + static_cast <std::size_t>(aardvark.width * aardvark.height)) {
            throw std::runtime_error("kewlaard_picture: KEWLAARD.SPR's pixels are not its size");
        }
        aardvark.pixels.assign(sprite.begin() + 4, sprite.end());
        for (std::size_t i = 0; i < aardvark.palette.size(); ++i) {
            aardvark.palette[i] = neutrino::from_vga6(pal[3 * i], pal[3 * i + 1], pal[3 * i + 2]);
        }
        return aardvark;
    }();
    return kewlaard;
}

} // namespace demoscene
