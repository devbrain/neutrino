#include "plasmas.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 5,
    .name = "Sine Plasma",
    .summary = "Plasmas from sine tables and palettes",
    .original_file = "PLASMA1, PLASMA, PLASMA2, PLASMA3, PLASMAT & GFXFX2's PLASMA2.PAS (1994-1995), plasma2.cpp "
                     "(retro-demoeffects), plasma (oldskewlish) & ADVISORY.ASM (1996)",
    .author = "Bas van Gaalen, Johan Gardhage, Pierre-Jean Turpeau & Daniel Vollmer",
    .math_formula = "c = S1[x + S1[y + i]] + S2[y + S1[j]]",
    .description = "Bas van Gaalen's table plasmas in chunky VGA cells, full screen, in windows, checkered and "
                   "in Mode Q, Johan Gardhage's palette-cycled plasma, Pierre-Jean Turpeau's plasmas fading "
                   "between palettes, Daniel Vollmer's plasma in text mode, then the gallery's own: four sine "
                   "waves through a turning palette.",
    .controls_hint = "Space: Next Plasma | Enter: a Key (PLASMA3, PLASMAT, ADVISORY) | P: PLASMA2 and Back "
                     "(PLASMA3) | V: Version (plasma) | End: Hidden Starfield (ADVISORY) | P: Palette Cycling, "
                     "Left/Right: Cycle Speed, R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_full_screen_plasma, make_window_plasma, make_assembler_plasma, make_checker_plasma,
            make_mode_q_plasma, make_cycled_plasma, make_palette_fade_plasma, make_text_mode_plasma,
            make_multi_wave_plasma});
    }}};
} // namespace

} // namespace demoscene
