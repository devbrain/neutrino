#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The stretch card's effects, in the order the card shows them: the gallery's own two after STRSCR
// share a source; Bas van Gaalen's programs (1994) and GFXFX2's (1995) have a source each.

/// The gallery's own, after STRSCR: a scroll text stretched row by row and wobbled by a sine.
[[nodiscard]] std::unique_ptr <effect_base> make_wobble_stretch_scroller();
/// EFFECT4: the 102x32 logo pulled down like an accordion, its rows one by one from the last.
[[nodiscard]] std::unique_ptr <effect_base> make_accordion_stretch();
/// The same with a second sine on its wobble.
[[nodiscard]] std::unique_ptr <effect_base> make_harmonic_wobble_stretch_scroller();
/// EFFECT2: the 102x32 logo melting down the screen in 22 strips.
[[nodiscard]] std::unique_ptr <effect_base> make_logo_melt();
/// STRETCH: the 157x41 logo of EXPLORER.INC stretched scanline by scanline.
[[nodiscard]] std::unique_ptr <effect_base> make_sine_row_stretch();
/// SCR_UP: a credits scroll rising up a 256x256 Mode Q screen.
[[nodiscard]] std::unique_ptr <effect_base> make_credits_roll();
/// GFXFX2's STRETCH (1995): a picture unrolled down the screen and up by the CRTC's offset.
[[nodiscard]] std::unique_ptr <effect_base> make_hardware_stretch();

} // namespace demoscene
