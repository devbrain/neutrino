#pragma once

#include "../effect_base.hh"

#include <memory>

namespace demoscene {

// The spiral card's effects, a source each, in the order the card shows them: Bas van Gaalen's
// spiral scrollers (1994-1995), then the gallery's own.

/// SPIRAL: a scroll text's glyph rows side by side along a still sine, in mode 13h.
[[nodiscard]] std::unique_ptr <effect_base> make_spiral_scroller();
/// SCR_SPRL: the same "a-la Amiga", on a sine that moves a step a retrace.
[[nodiscard]] std::unique_ptr <effect_base> make_amiga_spiral_scroller();
/// The gallery's own: a twisting column, a polar spiral and a sine ribbon.
[[nodiscard]] std::unique_ptr <effect_base> make_spiral_twister();

} // namespace demoscene
