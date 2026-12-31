#include "slide_font.hh"
#include "FONT_LBM.hh"

namespace demoscene {

const picture& slide_font() {
    static const picture font = decode_picture(assets::FONT_LBM_data());
    return font;
}

} // namespace demoscene
