#include "chaos_zooms.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 52,
    .name = "Chaos Zoom",
    .summary = "The screen zoomed back into itself",
    .original_file = "chaoszm (oldskewlish)",
    .author = "Pierre-Jean Turpeau",
    .math_formula = "p ← p(R(π + 0.1·sin 0.6t·cos 0.9t)·s·(x, y)), s = 0.98 + 0.02·sin 0.75t + 0.01·cos 1.5t",
    .description = "Pierre-Jean Turpeau's feedback zoom, the screen turned half round and scaled back into "
                   "itself, fed with noise, then the gallery's own, a word stamped into a screen zoomed into "
                   "itself with a jittered blur.",
    .controls_hint = "Space: Next Zoom | P: Palette (chaoszm) | P: Palette, +/-: Zoom, R: Clear (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_chaos_zoom, make_feedback_zoom});
    }}};
} // namespace

} // namespace demoscene
