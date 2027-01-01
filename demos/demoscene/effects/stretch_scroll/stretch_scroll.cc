#include "stretchers.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 40,
    .name = "Stretch & Wobble Scroller",
    .summary = "Logos stretched, wobbled and melted",
    .original_file = "STRSCR.PAS, EFFECT4.PAS, EFFECT2.PAS, STRETCH.PAS & SCR_UP.PAS (Bas van Gaalen, 1994), "
                     "GFXFX2's STRETCH.PAS (1995)",
    .author = "Bas van Gaalen",
    .math_formula = "offset = diffsin[(y+i1+i2)&63]; pos = (add + repy + stab[(i2+add+x)&255])·320",
    .description = "A scroll text stretched row by row and wobbled by a sine, a logo pulled down like an "
                   "accordion, a logo melting down the screen, a logo stretched row by row, a credits scroll, "
                   "and a picture unrolled by the CRTC's offset.",
    .controls_hint = "Space: Next Stretcher | B: Copper Backdrop | W: Wobble Amp, Up/Down: Stretch, "
                     "Left/Right: Speed (the gallery's own) | Enter: a Key (STRETCH, SCR_UP, GFXFX2's STRETCH)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_wobble_stretch_scroller, make_accordion_stretch, make_harmonic_wobble_stretch_scroller, make_logo_melt,
            make_sine_row_stretch, make_credits_roll, make_hardware_stretch});
    }}};
} // namespace

} // namespace demoscene
