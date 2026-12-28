#include "metaballs.hh"
#include "../variants_effect.hh"
#include "../../effects.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 23,
    .name = "Isosurface Metaballs",
    .original_file = "metaballs.cpp & blobs.cpp (retro-demoeffects)",
    .author = "Johan Gardhage",
    .math_formula = "Σ 50·r_i / |p - p_i| ≥ 50",
    .description = "Johan Gardhage's threshold metaballs and wandering additive blobs, then the gallery's own "
                   "iridescent potential field.",
    .controls_hint = "Space: Next Metaballs | M: Mode, C: Theme, Up/Down: Size, W/S: Speed, R: Reset (the gallery's "
                     "own)",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<variants_effect>(std::vector<variants_effect::make_variant>{
            make_threshold_metaballs, make_additive_blobs, make_liquid_metaballs});
    }}};
} // namespace

} // namespace demoscene
