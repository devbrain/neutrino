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
    .original_file = "the gallery's own, after SCR_DYPP.PAS, & DYCP.PAS, SCR_SIN.PAS, GRAPHSCR.PAS, VGASCROL.PAS & "
                     "SCR_VGA.PAS (1994-1995)",
    .author = "the gallery, after Bas van Gaalen, then Bas van Gaalen",
    .math_formula = "y(x, t) = y_0 + A_1 · sin(k_1 x + ω_1 t) + A_2 · cos(k_2 x + ω_2 t)",
    .description = "The gallery's own pixel columns on two sines after Bas van Gaalen's SCR_DYPP, then his "
                   "characters riding a sine (DYCP), loose dots after Future Crew's Unreal and three plain "
                   "scrollers.",
    .controls_hint = "Space: Next Scroller | Up/Down: Amplitude, Left/Right: Speed, T: Text, R: Reset "
                     "(the gallery's own) | Enter: a Key (the others)",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_dypp_scroller, make_dycp, make_dot_matrix_scroll, make_word_scroll, make_pixel_scroll,
            make_hue_scroll});
    }}};
} // namespace

} // namespace demoscene
