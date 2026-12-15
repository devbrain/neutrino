//
// Created by igor on 15/12/2026.
//

#pragma once

#include <neutrino/video/painter/draw_geometry.hh>

#include <vector>

namespace neutrino::detail::drawing {
    /// @brief A picture's clamp for draw_mesh (painter.md §2.18): every triangle of @p indices whose
    ///        points leave 0..1 is cut along the picture's edges, its pieces' corners added to
    ///        @p corners and their points clamped; triangles within the picture are kept as they
    ///        are. Afterwards every point is within 0..1. Pieces of neighbouring triangles meet
    ///        exactly: an edge two triangles share is cut at one point in both.
    void clamp_to_picture(std::vector <vertex>& corners, std::vector <int>& indices);
}
