#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

/// TEX.PAS: an object turning, environment- and texture-mapped over a depth buffer.
[[nodiscard]] std::unique_ptr <effect_base> make_textured_objects();
/// The gallery's own chrome polyhedra: polyhedra turning with quaternions, environment-mapped.
[[nodiscard]] std::unique_ptr <effect_base> make_chrome_polyhedra();

} // namespace demoscene
