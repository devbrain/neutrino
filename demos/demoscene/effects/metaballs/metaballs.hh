#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The metaballs card's effects, a source each, in the order the card shows them: Johan
// Gardhage's metaballs and blobs (retro-demoeffects), Pierre-Jean Turpeau's (oldskewlish), then
// the gallery's own.

/// metaballs.cpp: five balls whose field over a threshold is white.
[[nodiscard]] std::unique_ptr <effect_base> make_threshold_metaballs();
/// blobs.cpp: 160 radial blobs added up where they overlap, wandering at random.
[[nodiscard]] std::unique_ptr <effect_base> make_additive_blobs();
/// metaballs2.cpp: four metaballs on ellipses under a palette with a specular highlight.
[[nodiscard]] std::unique_ptr <effect_base> make_lit_metaballs();
/// metaball: eight metaballs in fixed point, in six styles with a shininess key.
[[nodiscard]] std::unique_ptr <effect_base> make_styled_metaballs();
/// The gallery's own: a potential field in three styles.
[[nodiscard]] std::unique_ptr <effect_base> make_liquid_metaballs();

} // namespace demoscene
