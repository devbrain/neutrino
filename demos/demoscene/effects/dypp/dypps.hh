#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The DYPP card's effects, a source each, in the order the card shows them: the gallery's own
// after Bas van Gaalen's SCR_DYPP, his other sine scrollers (1994-1995), then his plain ones.

/// The gallery's own, after SCR_DYPP: a sine scroller, each pixel column on its own point of two
/// sines.
[[nodiscard]] std::unique_ptr <effect_base> make_dypp_scroller();
/// DYCP: each character of a line of text riding its own point of a sine.
[[nodiscard]] std::unique_ptr <effect_base> make_dycp();
/// SCR_SIN: a scroll of loose dots on two sines, after the scroll of Future Crew's Unreal.
[[nodiscard]] std::unique_ptr <effect_base> make_dot_matrix_scroll();
/// GRAPHSCR: the 8x8 font scrolled at twice its size in rows of blue and cyan.
[[nodiscard]] std::unique_ptr <effect_base> make_word_scroll();
/// VGASCROL: the 8x8 font scrolled a pixel a retrace in rows from blue to light cyan.
[[nodiscard]] std::unique_ptr <effect_base> make_pixel_scroll();
/// SCR_VGA: the 8x16 font scrolled a pixel a retrace in the BIOS palette's shifting hues.
[[nodiscard]] std::unique_ptr <effect_base> make_hue_scroll();

} // namespace demoscene
