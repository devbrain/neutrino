#include "fires.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 8,
    .name = "Fire",
    .summary = "Burning cubes, words, matches and fire",
    .original_file = "3D_FCUBE.PAS (1994), firecube.cpp, firelogo.cpp & fire.cpp (retro-demoeffects), fire "
                     "(oldskewlish) & BURN.PAS",
    .author = "Bas van Gaalen, Johan Gardhage, Pierre-Jean Turpeau, Frank Jan Sorensen, Joachim Fenkes & "
              "Stefan Goehler",
    .math_formula = "c(x, y) ← (c(x, y) + c(x-2, y+1) + c(x+1, y+1) + c(x, y+2)) / 4 - 1",
    .description = "Bas van Gaalen's cube on fire, its filled faces fading upwards as they turn, Johan "
                   "Gardhage's burning wireframe cube, burning word and plain fire, Pierre-Jean Turpeau's taller "
                   "fire, Frank Jan Sorensen's BURN, lit by matches and put out by water, then the gallery's own "
                   "convection fire.",
    .controls_hint = "Space: Next Fire | A: Algorithm (fire) | M: a Match, W: Water, +/-: Intensity, C: Clear, "
                     "1..9: Burnability (BURN) | B: Ignition Burst, Left/Right: Wind, Up/Down: Cooling, "
                     "1..3: Emitter, R: Reset (the gallery's own)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_fired_cube, make_burning_wireframe, make_burning_text, make_eight_neighbour_fire, make_taller_fire,
            make_burn, make_convection_fire});
    }}};
} // namespace

} // namespace demoscene
