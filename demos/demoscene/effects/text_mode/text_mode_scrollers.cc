#include "scrollers.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 48,
    .name = "Text-Mode Scrollers",
    .summary = "Scrollers on a VGA text screen",
    .original_file = "SCR_TXT2, SCR_HUGE, SCR_SMTH, SCR_TXT1, SCROLL, SCROLL2, BIGSCROL, CHARTEST, SMTSCR & "
                     "SCRBUMP.PAS (1994-1995)",
    .author = "Bas van Gaalen & Sven van Heel",
    .math_formula = "cell(79, r) = font column; pel panning, line compare, DAC per scanline",
    .description = "Ten text-mode scrollers on an emulated VGA text screen: a TheDraw font with raster bars, "
                   "giant ROM-font blocks coarse and smooth, redefined-character sines, a C64-style font, and "
                   "ROM fonts in blocks of other sizes and speeds.",
    .controls_hint = "Space: Next Scroller | C: Raster Bars (TheDraw) | T: Next Program (SCROLL, SCROLL2) | "
                     "R: Restart",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_thedraw_scroller, make_huge_scroller, make_smooth_scroller, make_glyph_sine_scroller,
            make_block_font_scroller, make_big_scroller, make_rom_font_block_scroller, make_band_scroller,
            make_bump_scroller});
    }}};
} // namespace

} // namespace demoscene
