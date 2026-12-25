//
// Created by igor on 25/12/2026.
//

#pragma once

// The pixels of a triangle whose corners are pixels: its outline and its fill, as runs along
// the rows. Pure arithmetic, no renderer. Internal.

#include <neutrino/geometry_types.hh>

#include <array>
#include <vector>

namespace neutrino::detail::drawing {
    // A corner pixel: whole-pixel coordinates, held as doubles so a corner far off the target
    // does not overflow.
    struct corner_pixel {
        double x;
        double y;
    };

    // The pixels of a row from column first to column last, both included.
    struct pixel_run {
        int y;
        int first;
        int last;
    };

    enum class triangle_part { outline, fill };

    // The pixels of @p part of the triangle with the finite corner pixels @p corners that lie
    // within @p bounds, into @p out (cleared first): row by row from the top, left to right
    // within a row, every pixel once.
    //
    // An edge is the pixels nearest the line between the centres of its corner pixels: one in
    // every column it crosses when it runs closer to horizontal, one in every row otherwise; a
    // tie goes to the pixel below, or to the right. An edge has the same pixels whichever
    // corner it is taken from, so the triangle does not depend on the order of its corners.
    // The outline is its edges' pixels. The fill is, on every row, the pixels from the leftmost
    // edge pixel to the rightmost: the outline and all it encloses. Corners on one line make
    // the line between the outer two; three equal corners, the one pixel.
    //
    // The work is one pass over the rows of @p bounds the triangle reaches, whatever its size.
    // Exact while the corners' coordinates differ by less than 2^25. Up to 2^53 a pixel can
    // move by one; past that the pixels are only near the edges, as the coordinates lose their
    // low bits. The outline and the fill agree at any size.
    void triangle_runs(const std::array <corner_pixel, 3>& corners, triangle_part part, const rect& bounds,
                       std::vector <pixel_run>& out);
}
