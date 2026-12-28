#pragma once

#include "../effect_base.hh"

#include <memory>

namespace demoscene {

// The plasma card's effects, a source each, in the order the card shows them: Bas van Gaalen's
// table plasmas (1994-1995), then the gallery's own.

/// PLASMA1: the table plasma over the whole Mode X screen, in cells seven scanlines tall.
[[nodiscard]] std::unique_ptr <effect_base> make_full_screen_plasma();
/// PLASMA: the table plasma in a window, in cells five scanlines tall.
[[nodiscard]] std::unique_ptr <effect_base> make_window_plasma();
/// PLASMA2: the table plasma in assembler, in a taller window of cells two scanlines tall.
[[nodiscard]] std::unique_ptr <effect_base> make_assembler_plasma();
/// The gallery's own: four sine fields through a rotating palette.
[[nodiscard]] std::unique_ptr <effect_base> make_multi_wave_plasma();

} // namespace demoscene
