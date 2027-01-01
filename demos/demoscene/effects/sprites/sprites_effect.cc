#include "sprites.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 31,
    .name = "100 Additive Transparent Sprites",
    .summary = "Translucent sprites, balls and a snake",
    .original_file = "SPRITES2.PAS, SPRITES.PAS, SPRITES1.PAS & SPRITES3.PAS (Bas van Gaalen, 1994-1995) & "
                     "bobs (oldskewlish)",
    .author = "Bas van Gaalen, David Dahl & Pierre-Jean Turpeau",
    .math_formula = "P = P_bg | S_rgb; R|G=Yellow, R|B=Magenta, G|B=Cyan, R|G|B=White",
    .description = "The gallery's own 100 translucent RGB sprites combined by bits over a backdrop, after Bas van "
                   "Gaalen's SPRITES2; his rings over a scrolling pattern, 100 balls and 200 solid sprites; then "
                   "Pierre-Jean Turpeau's growing snake of shaded bobs.",
    .controls_hint = "Space: Next Sprites | F: Swarm Formation, +/-: Sprite Count, B: Backdrop Mode, C: Palette, "
                     "R: Reset (the gallery's own) | Enter: a Key (SPRITES, SPRITES1, SPRITES3) | R: Reset (bobs)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_multi_sprites, make_ring_sprites, make_ball_sprites, make_solid_sprites, make_bob_snake});
    }}};
} // namespace

} // namespace demoscene
