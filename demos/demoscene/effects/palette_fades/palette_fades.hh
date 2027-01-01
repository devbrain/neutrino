#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

/// PALTEST by Bas van Gaalen: his palette unit's fades and cycling on BOTS.PCX.
[[nodiscard]] std::unique_ptr <effect_base> make_fade_and_cycle();
/// XFADE by Bas van Gaalen: credits cross-faded in three DAC entries.
[[nodiscard]] std::unique_ptr <effect_base> make_cross_fade();
/// COPPER7 by Bas van Gaalen: lines of text faded in by copper bars.
[[nodiscard]] std::unique_ptr <effect_base> make_copper_fade_in();
/// fade by Johan Gardhage: a picture faded in from black and out again.
[[nodiscard]] std::unique_ptr <effect_base> make_picture_fade();

} // namespace demoscene
