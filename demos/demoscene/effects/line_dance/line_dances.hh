#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

/// linedance3.cpp: a spring chain driven round Lissajous orbits, mirrored like a kaleidoscope.
[[nodiscard]] std::unique_ptr <effect_base> make_line_dance();
/// Qix: a line whose ends bounce round the screen, trailing the lines it was.
[[nodiscard]] std::unique_ptr <effect_base> make_qix();

} // namespace demoscene
