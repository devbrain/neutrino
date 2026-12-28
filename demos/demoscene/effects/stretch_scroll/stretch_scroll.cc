#include "stretchers.hh"
#include "../variants_effect.hh"
#include "../../effects.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 40,
    .name = "Stretch & Wobble Scroller",
    .original_file = "STRSCR.PAS & EFFECT4.PAS (Bas van Gaalen, 1994)",
    .author = "Bas van Gaalen",
    .math_formula = "offset = diffsin[(y+i1+i2)&63]; pos = (add + repy + stab[(i2+add+x)&255])·320",
    .description = "Non-linear scanline stretching and horizontal sine wobble scroller with rubber-band accordion "
                   "distortion.",
    .controls_hint = "Space: Next Stretcher | B: Copper Backdrop | W: Wobble Amp, Up/Down: Stretch, "
                     "Left/Right: Speed (STRSCR)",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<variants_effect>(std::vector<variants_effect::make_variant>{
            make_strscr_stretcher, make_effect4_stretcher, make_harmonic_stretcher});
    }}};
} // namespace

} // namespace demoscene
