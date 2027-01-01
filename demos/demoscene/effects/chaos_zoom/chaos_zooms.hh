#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The chaos zoom card's effects, a source each, in the order the card shows them: Pierre-Jean
// Turpeau's (oldskewlish), then the gallery's own.

/// chaoszm: the screen turned half round and scaled back into itself, fed with noise.
[[nodiscard]] std::unique_ptr <effect_base> make_chaos_zoom();
/// The gallery's own feedback zoom: a word stamped each step into the screen zoomed into itself
/// with a jittered blur.
[[nodiscard]] std::unique_ptr <effect_base> make_feedback_zoom();

} // namespace demoscene
