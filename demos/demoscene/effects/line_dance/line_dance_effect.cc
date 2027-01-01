#include "line_dances.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 35,
    .name = "Kaleidoscope Line Dance",
    .summary = "Lines dancing in mirrors and bouncing",
    .original_file = "the gallery's own, after linedance3.cpp (retro-demoeffects)",
    .author = "the gallery, after Johan Gardhage",
    .math_formula = "P_i = (P_i + P_{i-1}) / (2 + k/N); Sym: (x, y), (W-x, y), (x, H-y), (W-x, H-y)",
    .description = "The gallery's own spring chain after Johan Gardhage's, trailing a swinging head in mirrors, "
                   "then its Qix, a line whose ends bounce round the screen, trailing fading copies.",
    .controls_hint = "Space: Next Dance | M: Symmetry Mode, +/-: Damping, A: Motion Blur, C: Theme, R: Reset "
                     "(linedance3.cpp) | +/-: Trail, C: Theme, R: Restart (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_line_dance, make_qix});
    }}};
} // namespace

} // namespace demoscene
