#pragma once

#include "../effect_base.hh"

#include <memory>

namespace demoscene {

// The metaballs card's effects, a source each, in the order the card shows them: Johan
// Gardhage's metaballs and blobs (retro-demoeffects), then the gallery's own.

/// metaballs.cpp: five balls whose field over a threshold is white.
[[nodiscard]] std::unique_ptr <effect_base> make_threshold_metaballs();
/// blobs.cpp: 160 radial blobs added up where they overlap, wandering at random.
[[nodiscard]] std::unique_ptr <effect_base> make_additive_blobs();
/// The gallery's own: a potential field in three styles.
[[nodiscard]] std::unique_ptr <effect_base> make_liquid_metaballs();

} // namespace demoscene
