#include "rotozooms.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 25,
    .name = "Texture Rotozoomer",
    .original_file = "TEXTURE.PAS (Stefan Ohrhallinger, 1993) & rotozoom.cpp (retro-demoeffects & oldskewlish)",
    .author = "Stefan Ohrhallinger, Johan Gardhage & Pierre-Jean Turpeau",
    .math_formula = "(u, v) = (x·IncX + y·IncY, x·IncY - y·IncX) / 256; [u, v]ᵀ = (1/z)·R(θ)·[x - x_c, y - y_c]ᵀ",
    .description = "Stefan Ohrhallinger's AARDVARK mascot tiled over the whole screen, turning and shrinking, "
                   "then the gallery's own rotozoomer over procedural textures.",
    .controls_hint = "Space: Next Rotozoomer | Enter: a Key (TEXTURE) | Left/Right: Spin, Up/Down: Zoom, "
                     "T: Texture, C: Theme, R: Reset (the procedural one)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_texture_screen, make_rotozoomer});
    }}};
} // namespace

} // namespace demoscene
