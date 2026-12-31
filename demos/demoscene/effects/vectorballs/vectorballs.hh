#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

/// VECTBALL.PAS: 48 balls morphing through eight shapes, then a fountain of them.
[[nodiscard]] std::unique_ptr <effect_base> make_morphing_balls();
/// The gallery's own vectorballs: shapes of shaded spheres turning with a quaternion.
[[nodiscard]] std::unique_ptr <effect_base> make_shaded_balls();

} // namespace demoscene
