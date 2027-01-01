#include "dwitters.hh"
#include "../../gallery/effects.hh"
#include "../../gallery/variants_effect.hh"

#include <memory>
#include <vector>

namespace demoscene {

namespace {
const registration card{{
    .number = 58,
    .name = "Dwitter One-Liners",
    .summary = "27 demos of 140 characters at most",
    .original_file = "dwitter (oldskewlish), after 27 dweets of dwitter.net",
    .author = "Pierre-Jean Turpeau, after smtsjhr, katkip, Renaud___, icecuber, cantelope, lionleaf, recursive "
              "and others",
    .math_formula = "u(t): at most 140 characters of JavaScript a frame, through fillRect on a canvas scaled to 320 "
                    "wide",
    .description = "Size-coding: 27 dweets, each a demo of at most 140 characters from dwitter.net, in Pierre-Jean "
                   "Turpeau's C, drawn through a fillRect on a canvas scaled to the screen.",
    .controls_hint = "Space: Next Dweet",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_dweet_u26, make_dweet_u00, make_dweet_u01, make_dweet_u02, make_dweet_u03,
            make_dweet_u04, make_dweet_u05, make_dweet_u06, make_dweet_u07, make_dweet_u08,
            make_dweet_u09, make_dweet_u10, make_dweet_u11, make_dweet_u12, make_dweet_u13,
            make_dweet_u14, make_dweet_u15, make_dweet_uu16, make_dweet_u17, make_dweet_u18,
            make_dweet_u19, make_dweet_u20, make_dweet_u21, make_dweet_u22, make_dweet_u23,
            make_dweet_u24, make_dweet_u25});
    }}};
} // namespace

} // namespace demoscene
