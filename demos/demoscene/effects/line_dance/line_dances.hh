#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

/// The gallery's own, after linedance3.cpp: a spring chain trailing a swinging head, in mirrors.
[[nodiscard]] std::unique_ptr <effect_base> make_line_dance();
/// The gallery's own Qix: a line whose ends bounce round the screen, trailing the lines it was.
[[nodiscard]] std::unique_ptr <effect_base> make_qix();

} // namespace demoscene
