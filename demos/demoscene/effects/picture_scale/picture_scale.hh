#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

/// SCALE by Bas van Gaalen: BOTS.PCX scaled and mirrored by his scalepic.
[[nodiscard]] std::unique_ptr <effect_base> make_scaled_picture();
/// EFFECT3 by Bas van Gaalen: the 102x32 logo blown up a pixel size a retrace.
[[nodiscard]] std::unique_ptr <effect_base> make_logo_zoom();
/// EFFECT5 by Bas van Gaalen: the 102x32 logo scaled up a size a retrace.
[[nodiscard]] std::unique_ptr <effect_base> make_logo_scaling();

} // namespace demoscene
