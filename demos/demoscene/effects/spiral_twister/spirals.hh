#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The spiral card's effects, a source each, in the order the card shows them: Bas van Gaalen's
// spiral scrollers (1994-1995), Johan Gardhage's twist scroller (retro-demoeffects), Pierre-Jean
// Turpeau's twister (oldskewlish), then the gallery's own.

/// SPIRAL: a scroll text's glyph rows side by side along a still sine, in mode 13h.
[[nodiscard]] std::unique_ptr <effect_base> make_spiral_scroller();
/// SCR_SPRL: the same "a-la Amiga", on a sine that moves a step a retrace.
[[nodiscard]] std::unique_ptr <effect_base> make_amiga_spiral_scroller();
/// twister2.cpp: a line of text scrolling round a twisting bar.
[[nodiscard]] std::unique_ptr <effect_base> make_twist_scroller();
/// twister: a twisting bar with shaded faces, a black outline and a drop shadow.
[[nodiscard]] std::unique_ptr <effect_base> make_outlined_twister();
/// The gallery's own: a twisting column, a polar spiral and a sine ribbon.
[[nodiscard]] std::unique_ptr <effect_base> make_spiral_twister();

} // namespace demoscene
