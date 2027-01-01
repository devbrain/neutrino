#include "picture_scale.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 54,
    .name = "Picture Scale & Mirror",
    .summary = "Pictures scaled, turned and mirrored",
    .original_file = "SCALE.PAS, EFFECT3.PAS & EFFECT5.PAS",
    .author = "Bas van Gaalen",
    .math_formula = "src(i, j) = (round(i·w / Δx), round(j·h / Δy))",
    .description = "Pictures drawn into any rectangle by nearest pixels: BOTS.PCX bounced, turned, zoomed and "
                   "mirrored, and the 102x32 logo blown up and scaled.",
    .controls_hint = "Space: Next Program | Enter: a Key",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_scaled_picture, make_logo_zoom, make_logo_scaling});
    }}};
} // namespace

} // namespace demoscene
