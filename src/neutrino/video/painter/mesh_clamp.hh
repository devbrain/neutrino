//
// Created by igor on 15/12/2026.
//

#pragma once

#include <neutrino/video/painter/draw_geometry.hh>

#include <span>
#include <vector>

namespace neutrino::detail::drawing {
    /// @brief A picture's clamp for draw_mesh (painter.md §2.18): every triangle of @p indices whose
    ///        points leave 0..1 is cut along the picture's edges, its pieces' corners added to
    ///        @p corners and their points clamped; triangles within the picture are kept as they
    ///        are. Afterwards every point is within 0..1. Pieces of neighbouring triangles meet
    ///        exactly: an edge two triangles share is cut at one point in both.
    void clamp_to_picture(std::vector <vertex>& corners, std::vector <int>& indices);

    /// @brief A layer's cut (painter.md §2.19): the triangles of @p indices kept to the part of
    ///        the grid laid from @p from to @p to. @p laid gives each of @p corners the point it
    ///        was laid on, before the effects. A triangle laid wholly within is kept as it is;
    ///        one laid partly past an edge is cut along it, by the laid points, and the pieces
    ///        past it dropped, their corners added to @p corners; one laid wholly past is
    ///        dropped. The drawn points are left as the effects left them. Pieces of
    ///        neighbouring triangles meet exactly, as clamp_to_picture()'s do.
    void keep_laid_within(std::vector <vertex>& corners, std::vector <int>& indices,
                          std::span <const uv_pos> laid, uv_pos from, uv_pos to);
}
