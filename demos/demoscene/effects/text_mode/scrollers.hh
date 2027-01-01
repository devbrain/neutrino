#pragma once

#include "../../gallery/effect_base.hh"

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
/// SCROLL: a C64-style proportional font of block characters; T steps to SCROLL2's one cell.
[[nodiscard]] std::unique_ptr <effect_base> make_block_font_scroller();
/// BIGSCROL: the 8x16 ROM font blown up to 5x3 grey block cells a pixel.
[[nodiscard]] std::unique_ptr <effect_base> make_big_scroller();
/// CHARTEST: the 8x8 ROM font at 1x2 cells a pixel, a cell a retrace.
[[nodiscard]] std::unique_ptr <effect_base> make_rom_font_block_scroller();
/// SMTSCR (with Sven van Heel): the 8x8 ROM font in a band scrolled by pel panning above a split.
[[nodiscard]] std::unique_ptr <effect_base> make_band_scroller();
/// SCRBUMP: a sine scroll of two-pixel dashes in eight redefined characters.
[[nodiscard]] std::unique_ptr <effect_base> make_bump_scroller();

} // namespace demoscene
