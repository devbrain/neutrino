#include "tunnels.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 26,
    .name = "Textured 3D Cylinder Tunnel",
    .summary = "Flying down textured tunnels",
    .original_file = "rototunnel.cpp (retro-demoeffects) & wormhole (oldskewlish)",
    .author = "Johan Gardhage & Pierre-Jean Turpeau",
    .math_formula = "u = (atan2(dy, dx)/π)·W + roll·t; v = (D / √(dx²+dy²)) + spd·t",
    .description = "The gallery's own cylinder tunnel after Johan Gardhage's, its vanishing point swaying, "
                   "Pierre-Jean Turpeau's bent wormhole fading between textures, then the gallery's own fractal "
                   "plasma tunnel over its reflection.",
    .controls_hint = "Space: Next Tunnel | P: Pattern (Stone, Hex, Organic), C: Theme, Up/Down: Speed, "
                     "Left/Right: Roll, R: Reset (the cylinder tunnel) | M: Map (wormhole) | P: Palette, "
                     "+/-: Speed, R: New Plasma (the plasma tunnel)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_rototunnel, make_bent_wormhole, make_plasma_tunnel});
    }}};
} // namespace

} // namespace demoscene
