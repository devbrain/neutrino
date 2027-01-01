#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// Bas van Gaalen's stretchers (1994), then GFXFX2's (1995), a source for each program; their card
// shows them in this order.

/// STRSCR: a scroll text stretched scanline by scanline and wobbled by a sine.
[[nodiscard]] std::unique_ptr <effect_base> make_strscr_stretcher();
/// EFFECT4: the 102x32 logo pulled down like an accordion, its rows one by one from the last.
[[nodiscard]] std::unique_ptr <effect_base> make_effect4_stretcher();
/// STRSCR with a second sine on its wobble.
[[nodiscard]] std::unique_ptr <effect_base> make_harmonic_stretcher();
/// EFFECT2: the 102x32 logo melting down the screen in 22 strips.
[[nodiscard]] std::unique_ptr <effect_base> make_logo_melt();
/// STRETCH: the 157x41 logo of EXPLORER.INC stretched scanline by scanline.
[[nodiscard]] std::unique_ptr <effect_base> make_explorer_stretch();
/// SCR_UP: a credits scroll rising up a 256x256 Mode Q screen.
[[nodiscard]] std::unique_ptr <effect_base> make_credits_roll();
/// GFXFX2's STRETCH (1995): a picture unrolled down the screen and up by the CRTC's offset.
[[nodiscard]] std::unique_ptr <effect_base> make_hardware_stretch();

} // namespace demoscene
