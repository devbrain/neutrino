#include "scrollers.hh"
#include "../variants_effect.hh"
#include "../../effects.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 48,
    .name = "Text-Mode Scrollers",
    .original_file = "SCR_TXT2, SCR_HUGE, SCR_SMTH, SCR_TXT1 & SCROLL.PAS (1994)",
    .author = "Bas van Gaalen & Sven van Heel",
    .math_formula = "cell(79, r) = font column; pel panning, line compare, DAC per scanline",
    .description = "Five 1994 text-mode scrollers on an emulated VGA text screen: a TheDraw font with raster bars, "
                   "giant ROM-font blocks coarse and smooth, a redefined-character sine and a C64-style font.",
    .controls_hint = "Space: Next Scroller | C: Raster Bars (TheDraw) | R: Restart",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<variants_effect>(std::vector<variants_effect::make_variant>{
            make_thedraw_scroller, make_huge_scroller, make_smooth_scroller, make_glyph_sine_scroller,
            make_oldy_scroller});
    }}};
} // namespace

} // namespace demoscene
