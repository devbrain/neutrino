#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The copper card's effects, a source each, in the order the card shows them: Bas van Gaalen's
// coppers (1994), his two of GFXFX2 (1995), then the gallery's own.

/// COPPER5: red, green and blue bars on a sine, set in DAC entry 0 scanline by scanline.
[[nodiscard]] std::unique_ptr <effect_base> make_color_mix_copper();
/// COPPER, COPPER2 and COPPER3: bars that grow a colour longer each, in DAC entry 0.
[[nodiscard]] std::unique_ptr <effect_base> make_growing_bands_copper();
/// COPPER4: the growing bars as a still, dithered mode-13h backdrop under a shadowed title.
[[nodiscard]] std::unique_ptr <effect_base> make_dithered_copper();
/// GFXFX2's COPPER3 (1995): COPPER5's bars, steeper, on 360 scanlines.
[[nodiscard]] std::unique_ptr <effect_base> make_sharp_bars_copper();
/// GFXFX2's COPPER4 (1995): COPPER5's bars behind 80x50 text, and a rainbow on the text.
[[nodiscard]] std::unique_ptr <effect_base> make_text_copper();
/// The gallery's own: bars on sines, their brightness summed per scanline, over a mirror floor.
[[nodiscard]] std::unique_ptr <effect_base> make_metallic_copper();

} // namespace demoscene
