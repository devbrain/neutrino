#include "particles.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 50,
    .name = "Particles",
    .summary = "Particle explosions and fountains",
    .original_file = "particles.cpp (retro-demoeffects) & particle (oldskewlish)",
    .author = "Johan Gardhage & Pierre-Jean Turpeau",
    .math_formula = "v += a·dt, p += v·dt",
    .description = "Particle physics: Johan Gardhage's explosions falling and bouncing in a glow, then "
                   "Pierre-Jean Turpeau's fountains, each particle with its mass and life.",
    .controls_hint = "Space: Next Particles | M: Flow, D: Drawing (particle)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_exploding_particles, make_particle_flows});
    }}};
} // namespace

} // namespace demoscene
