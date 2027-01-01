#include "metaballs.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 23,
    .name = "Isosurface Metaballs",
    .summary = "Blobs merging as they pass",
    .original_file = "metaballs.cpp, blobs.cpp & metaballs2.cpp (retro-demoeffects) & metaball (oldskewlish)",
    .author = "Johan Gardhage & Pierre-Jean Turpeau",
    .math_formula = "Σ 50·r_i / |p - p_i| ≥ 50",
    .description = "Johan Gardhage's threshold metaballs, wandering additive blobs and lit metaballs, "
                   "Pierre-Jean Turpeau's fixed-point metaballs in six styles, then the gallery's own "
                   "potential field in three styles.",
    .controls_hint = "Space: Next Metaballs | T: Style, L: Shininess (metaball) | M: Mode, C: Theme, Up/Down: Size, "
                     "W/S: Speed, R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_threshold_metaballs, make_additive_blobs, make_lit_metaballs, make_styled_metaballs,
            make_liquid_metaballs});
    }}};
} // namespace

} // namespace demoscene
