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
    .summary = "Textures turning and zooming",
    .original_file = "TEXTURE.PAS (Stefan Ohrhallinger, 1993), LABER.PAS (Daniel Vollmer, 1996) & rotozoom.cpp "
                     "(retro-demoeffects & oldskewlish)",
    .author = "Stefan Ohrhallinger, Daniel Vollmer after Paul H. Kahler, Johan Gardhage & Pierre-Jean Turpeau",
    .math_formula = "(u, v) = (x·IncX + y·IncY, x·IncY - y·IncX) / 256; [u, v]ᵀ = (1/z)·R(θ)·[x - x_c, y - y_c]ᵀ",
    .description = "Stefan Ohrhallinger's AARDVARK mascot tiled over the whole screen, turning and shrinking, "
                   "Daniel Vollmer's XOR pattern smearing as a part of it is redrawn a frame, then the gallery's "
                   "own rotozoomer over procedural textures.",
    .controls_hint = "Space: Next Rotozoomer | Enter: a Key (TEXTURE) | 1/2: Planes (LABER) | Left/Right: Spin, "
                     "Up/Down: Zoom, T: Texture, C: Theme, R: Reset (the procedural one)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_shrinking_rotozoom, make_smeared_rotozoom, make_rotozoomer});
    }}};
} // namespace

} // namespace demoscene
