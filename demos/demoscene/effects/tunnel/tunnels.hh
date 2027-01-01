#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The tunnel card's effects, a source each, in the order the card shows them: the gallery's own
// after Johan Gardhage's (retro-demoeffects), Pierre-Jean Turpeau's (oldskewlish), then the
// gallery's own plasma tunnel.

/// The gallery's own, after rototunnel.cpp: a textured cylinder tunnel, its vanishing point swaying.
[[nodiscard]] std::unique_ptr <effect_base> make_rototunnel();
/// wormhole: a texture scrolled through a bent ring map, fading to the next every ten seconds.
[[nodiscard]] std::unique_ptr <effect_base> make_bent_wormhole();
/// plasma tunnel: a tunnel lined with a fractal plasma over its own reflection.
[[nodiscard]] std::unique_ptr <effect_base> make_plasma_tunnel();

} // namespace demoscene
