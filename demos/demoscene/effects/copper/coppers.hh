#pragma once

#include "../effect_base.hh"

#include <memory>

namespace demoscene {

// The copper card's effects, a source each, in the order the card shows them: Bas van Gaalen's
// colour-mix copper (1994), then the gallery's own.

/// COPPER5: red, green and blue bars on a sine, set in DAC entry 0 scanline by scanline.
[[nodiscard]] std::unique_ptr <effect_base> make_color_mix_copper();
/// The gallery's own: metallic bars on sines over a mirror floor.
[[nodiscard]] std::unique_ptr <effect_base> make_metallic_copper();

} // namespace demoscene
