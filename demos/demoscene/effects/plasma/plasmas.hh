#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The plasma card's effects, a source each, in the order the card shows them: Bas van Gaalen's
// table plasmas (1994-1995), Johan Gardhage's (retro-demoeffects), Pierre-Jean Turpeau's
// (oldskewlish), Daniel Vollmer's ADVISORY, then the gallery's own.

/// PLASMA1: the table plasma over the whole Mode X screen, in cells seven scanlines tall.
[[nodiscard]] std::unique_ptr <effect_base> make_full_screen_plasma();
/// PLASMA: the table plasma in a window, in cells five scanlines tall.
[[nodiscard]] std::unique_ptr <effect_base> make_window_plasma();
/// PLASMA2: the table plasma in assembler, in a taller window of cells two scanlines tall.
[[nodiscard]] std::unique_ptr <effect_base> make_assembler_plasma();
/// PLASMA3: the table plasma in mode 13h, each cell a 4x2 checker of two colours; P starts
/// GFXFX2's PLASMA2, the same plasma under another palette, and back.
[[nodiscard]] std::unique_ptr <effect_base> make_checker_plasma();
/// PLASMAT: the table plasma in Mode Q, 256x256, under a palette of three sines.
[[nodiscard]] std::unique_ptr <effect_base> make_mode_q_plasma();
/// plasma2.cpp: a plasma worked out once and moved by adding to its colours.
[[nodiscard]] std::unique_ptr <effect_base> make_cycled_plasma();
/// plasma: one plasma drawn four ways, its palettes fading from one to the next.
[[nodiscard]] std::unique_ptr <effect_base> make_palette_fade_plasma();
/// ADVISORY: a plasma in text mode, two rows of it to a character, with a starfield on End.
[[nodiscard]] std::unique_ptr <effect_base> make_text_mode_plasma();
/// The gallery's own: four sine fields through a rotating palette.
[[nodiscard]] std::unique_ptr <effect_base> make_multi_wave_plasma();

} // namespace demoscene
