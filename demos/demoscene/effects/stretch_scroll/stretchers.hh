#pragma once

#include "../effect_base.hh"

#include <memory>

namespace demoscene {

// Bas van Gaalen's stretchers (1994), a source for each program; their card shows them in this order.

/// STRSCR: a scroll text stretched scanline by scanline and wobbled by a sine.
[[nodiscard]] std::unique_ptr <effect_base> make_strscr_stretcher();
/// EFFECT4: a logo whose scanline near its bottom is pulled down like an accordion.
[[nodiscard]] std::unique_ptr <effect_base> make_effect4_stretcher();
/// STRSCR with a second sine on its wobble.
[[nodiscard]] std::unique_ptr <effect_base> make_harmonic_stretcher();

} // namespace demoscene
