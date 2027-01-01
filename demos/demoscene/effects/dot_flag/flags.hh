#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The dot flag card's effects, a source each, in the order the card shows them.

/// The gallery's own: a cloth of 80x50 dots waving on travelling sines, its flags on a key.
[[nodiscard]] std::unique_ptr <effect_base> make_waving_flag();
/// dotflag.cpp: the Swedish flag as dots waving on a sine.
[[nodiscard]] std::unique_ptr <effect_base> make_dotflag();
/// EFFECT: the 102x32 logo as dots smeared across the screen by two sines, never cleared.
[[nodiscard]] std::unique_ptr <effect_base> make_logo_smear();

} // namespace demoscene
