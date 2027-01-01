#pragma once

#include "../../gallery/effect_base.hh"

#include <memory>

namespace demoscene {

// The glenz card's effects, a source each, in the order the card shows them.

/// The gallery's own: translucent polyhedra, a cube, an octahedron and a rhombic dodecahedron, their
/// faces added to each other.
[[nodiscard]] std::unique_ptr <effect_base> make_glenz_vector();
/// glenzcube.cpp: a cube with a pyramid on each face, its faces' colours added up.
[[nodiscard]] std::unique_ptr <effect_base> make_glenz_cube();
/// glenzshadedcube.cpp: a glenz cube lit flat, its back faces at half the light.
[[nodiscard]] std::unique_ptr <effect_base> make_shaded_glenz_cube();

} // namespace demoscene
