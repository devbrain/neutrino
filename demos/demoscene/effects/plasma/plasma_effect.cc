#include "plasmas.hh"
#include "../variants_effect.hh"
#include "../../effects.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 5,
    .name = "Sine Plasma",
    .original_file = "PLASMA1, PLASMA & PLASMA2.PAS (1994-1995)",
    .author = "Bas van Gaalen",
    .math_formula = "c = S1[x + S1[y + i]] + S2[y + S1[j]]",
    .description = "Bas van Gaalen's table plasmas in chunky VGA cells, full screen and in windows, "
                   "then the gallery's own: harmonic sine waves through a rotating palette.",
    .controls_hint = "Space: Next Plasma | P: Palette Cycling, Left/Right: Cycle Speed, R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<variants_effect>(std::vector<variants_effect::make_variant>{
            make_full_screen_plasma, make_window_plasma, make_assembler_plasma, make_multi_wave_plasma});
    }}};
} // namespace

} // namespace demoscene
