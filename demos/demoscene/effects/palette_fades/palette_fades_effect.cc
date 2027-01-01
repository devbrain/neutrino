#include "palette_fades.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 53,
    .name = "Palette Fades",
    .summary = "Pictures fading and cycling by palette",
    .original_file = "PALTEST.PAS, XFADE.PAS, COPPER7.PAS & fade.cpp (retro-demoeffects)",
    .author = "Bas van Gaalen & Johan Gardhage",
    .math_formula = "c_k = c·k / 64",
    .description = "The picture stays and the palette moves: Bas van Gaalen's fades, cycling and cross-fades "
                   "and a copper fade-in, then Johan Gardhage's fade.",
    .controls_hint = "Space: Next Program | Enter: a Key (PALTEST, XFADE, COPPER7)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_fade_and_cycle, make_cross_fade, make_copper_fade_in, make_picture_fade});
    }}};
} // namespace

} // namespace demoscene
