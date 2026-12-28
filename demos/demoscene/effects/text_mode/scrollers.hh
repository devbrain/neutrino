#pragma once

#include "../effect_base.hh"

#include <memory>

namespace demoscene {

// Bas van Gaalen's text-mode scrollers (1994), a source each; their card shows them in this order.

/// SCR_TXT2: a TheDraw multicolour font; C toggles TXTSCR2's raster bars.
[[nodiscard]] std::unique_ptr <effect_base> make_thedraw_scroller();
/// SCR_HUGE: the 8x16 ROM font blown up to 4x3 cells a pixel, coarse scrolled.
[[nodiscard]] std::unique_ptr <effect_base> make_huge_scroller();
/// SCR_SMTH (with Sven van Heel): giant letters scrolled pixel by pixel above a split screen.
[[nodiscard]] std::unique_ptr <effect_base> make_smooth_scroller();
/// SCR_TXT1: a sine scroll of redefined characters, every font pixel on its scanline.
[[nodiscard]] std::unique_ptr <effect_base> make_glyph_sine_scroller();
/// SCROLL: a C64-style proportional font of block characters.
[[nodiscard]] std::unique_ptr <effect_base> make_oldy_scroller();

} // namespace demoscene
