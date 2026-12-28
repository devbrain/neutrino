#include "fires.hh"
#include "../variants_effect.hh"
#include "../../effects.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 8,
    .name = "Convection Fire",
    .original_file = "3D_FCUBE.PAS (1994) & firecube.cpp (retro-demoeffects)",
    .author = "Bas van Gaalen & Johan Gardhage",
    .math_formula = "c(x, y) ← (c(x, y) + c(x-2, y+1) + c(x+1, y+1) + c(x, y+2)) / 4 - 1",
    .description = "Bas van Gaalen's cube on fire, its filled faces fading upwards as they turn, Johan "
                   "Gardhage's burning wireframe cube, then the gallery's own convection fire.",
    .controls_hint = "Space: Next Fire | B: Ignition Burst, Left/Right: Wind, Up/Down: Cooling, 1..3: Emitter, "
                     "R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<variants_effect>(std::vector<variants_effect::make_variant>{
            make_fired_cube, make_firecube, make_convection_fire});
    }}};
} // namespace

} // namespace demoscene
