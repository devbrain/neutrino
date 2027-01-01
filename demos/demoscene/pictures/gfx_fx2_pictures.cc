#include "gfx_fx2_pictures.hh"
#include "pascal_constants.hh"

#include "BOTS_PCX.hh"
#include "EXPLORER_INC.hh"
#include "GFXFX2_CEL.hh"
#include "GFXFX2_PCX.hh"

#include <neutrino/video/image/palette.hh>

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace demoscene {

const picture& bots_picture() {
    static const picture bots = decode_picture(assets::BOTS_PCX_data());
    return bots;
}

const picture& gfx_fx2_logo() {
    static const picture logo = decode_picture(assets::GFXFX2_CEL_data());
    return logo;
}

const picture& gfx_fx2_tiles() {
    static const picture tiles = decode_picture(assets::GFXFX2_PCX_data());
    return tiles;
}

const picture& explorer_logo() {
    static const picture logo = [] {
        picture explorer;
        explorer.width = 157;
        explorer.height = 41;
        explorer.pixels = pascal_bytes(assets::EXPLORER_INC_data(), "pic");
        const std::vector <std::uint8_t> pal = pascal_bytes(assets::EXPLORER_INC_data(), "pal");
        if (explorer.pixels.size() != 157 * 41 || pal.size() != 768) {
            throw std::runtime_error("explorer_logo: EXPLORER.INC's pic is not 157x41, or its pal not 256 colours");
        }
        for (std::size_t i = 0; i < explorer.palette.size(); ++i) {
            explorer.palette[i] = neutrino::from_vga6(pal[3 * i], pal[3 * i + 1], pal[3 * i + 2]);
        }
        return explorer;
    }();
    return logo;
}

} // namespace demoscene
