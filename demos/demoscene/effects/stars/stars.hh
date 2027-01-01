#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The starfield card's effects, a source each, in the order the card shows them: the gallery's own
// after STARS, Bas van Gaalen's (1994-1995), Johan Gardhage's (retro-demoeffects), then Pierre-Jean
// Turpeau's (oldskewlish).

/// The gallery's own, after STARS: a warp starfield in perspective with velocity streaks.
[[nodiscard]] std::unique_ptr <effect_base> make_warp_starfield();
/// ROT2: a starfield streaming at the viewer while the box it fills turns about three axes.
[[nodiscard]] std::unique_ptr <effect_base> make_rotating_starfield();
/// 3D_STARS: 300 stars flying at the viewer around the GFXFX2 logo in the corner.
[[nodiscard]] std::unique_ptr <effect_base> make_logo_stars();
/// stars.cpp: three layers of stars scrolling right at one, two and three pixels a frame.
[[nodiscard]] std::unique_ptr <effect_base> make_parallax_stars();
/// stars3.cpp: a cube of stars turning about three axes, the nearer the brighter.
[[nodiscard]] std::unique_ptr <effect_base> make_tumbling_stars();
/// starfld: stars flying at the viewer as lines, over three ways of clearing.
[[nodiscard]] std::unique_ptr <effect_base> make_trail_stars();

} // namespace demoscene
