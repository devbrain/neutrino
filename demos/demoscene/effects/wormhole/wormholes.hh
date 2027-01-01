#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The wormhole card's effects, a source each, in the order the card shows them: the gallery's
// own after Bas van Gaalen's WORMHOLE, his WORMHOL1 (1994), then Johan Gardhage's
// (retro-demoeffects).

/// WORMHOLE: rings swept along a Lissajous curve into a tunnel.
[[nodiscard]] std::unique_ptr <effect_base> make_second_reality_wormhole();
/// WORMHOL1: rings of dots strung along u_3d's sines into a bending tunnel.
[[nodiscard]] std::unique_ptr <effect_base> make_dot_wormhole();
/// wormhole.cpp: a 15x15 tile scrolled through a ring map made once.
[[nodiscard]] std::unique_ptr <effect_base> make_index_wormhole();

} // namespace demoscene
