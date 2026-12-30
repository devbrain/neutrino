#include "fires.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 8,
    .name = "Convection Fire",
    .original_file = "3D_FCUBE.PAS (1994), firecube.cpp, firelogo.cpp & fire.cpp (retro-demoeffects) & fire "
                     "(oldskewlish)",
    .author = "Bas van Gaalen, Johan Gardhage & Pierre-Jean Turpeau",
    .math_formula = "c(x, y) ← (c(x, y) + c(x-2, y+1) + c(x+1, y+1) + c(x, y+2)) / 4 - 1",
    .description = "Bas van Gaalen's cube on fire, its filled faces fading upwards as they turn, Johan "
                   "Gardhage's burning wireframe cube, burning word and plain fire, Pierre-Jean Turpeau's taller "
                   "fire, then the gallery's own convection fire.",
    .controls_hint = "Space: Next Fire | A: Algorithm (fire) | B: Ignition Burst, Left/Right: Wind, "
                     "Up/Down: Cooling, 1..3: Emitter, R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_fired_cube, make_firecube, make_firelogo, make_gardhage_fire, make_taller_fire,
            make_convection_fire});
    }}};
} // namespace

} // namespace demoscene
