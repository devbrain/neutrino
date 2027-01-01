#pragma once

#include "../../geometry/meshes.hh"

#include <cstddef>
#include <string_view>

namespace demoscene {

/// One of the objects of a program built with one of several: its mesh, the card's line for it,
/// and the first face drawn, counted from the farthest, so a solid can show only its nearest.
struct object_mesh {
    quad_mesh mesh;
    std::string_view description;
    std::size_t first_drawn = 0;
};

} // namespace demoscene
