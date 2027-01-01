#include "dypps.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 10,
    .name = "DYPP Sinus Scroller",
    .summary = "Text scrolling along sines",
    .original_file = "SCR_DYPP.PAS, DYCP.PAS, SCR_SIN.PAS, GRAPHSCR.PAS, VGASCROL.PAS & SCR_VGA.PAS (1994-1995)",
    .author = "Bas van Gaalen",
    .math_formula = "y(x, t) = y_0 + A_1 · sin(k_1 x + ω_1 t) + A_2 · cos(k_2 x + ω_2 t)",
    .description = "Bas van Gaalen's sine scrollers: pixel columns on two sines, characters riding a sine "
                   "(DYCP), and loose dots after Future Crew's Unreal; then three of his plain scrollers.",
    .controls_hint = "Space: Next Scroller | Up/Down: Amplitude, Left/Right: Speed, T: Text, R: Reset "
                     "(SCR_DYPP) | Enter: a Key (the others)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_dypp_scroller, make_dycp, make_dot_matrix_scroll, make_word_scroll, make_pixel_scroll,
            make_hue_scroll});
    }}};
} // namespace

} // namespace demoscene
