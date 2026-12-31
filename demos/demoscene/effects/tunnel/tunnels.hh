#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The tunnel card's effects, a source each, in the order the card shows them: Johan Gardhage's
// (retro-demoeffects), Pierre-Jean Turpeau's (oldskewlish), then the gallery's own.

/// rototunnel.cpp: a textured cylinder tunnel with a swaying camera and fog.
[[nodiscard]] std::unique_ptr <effect_base> make_rototunnel();
/// wormhole: a texture scrolled through a bent ring map, fading to the next every ten seconds.
[[nodiscard]] std::unique_ptr <effect_base> make_bent_wormhole();
/// plasma tunnel: a tunnel lined with a fractal plasma over its own reflection.
[[nodiscard]] std::unique_ptr <effect_base> make_plasma_tunnel();

} // namespace demoscene
