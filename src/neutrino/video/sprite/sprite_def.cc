//
// Created by igor on 12/07/2026.
//

#include <neutrino/video/sprite/sprite_def.hh>

#include <cstddef>
#include <string>

namespace neutrino {
    point origin_for(sprite_origin_rule rule, dim size) noexcept {
        const int w = size.width;
        const int h = size.height;
        switch (rule) {
        case sprite_origin_rule::top_left:      return point{0,     0};
        case sprite_origin_rule::top_center:    return point{w / 2, 0};
        case sprite_origin_rule::top_right:     return point{w,     0};
        case sprite_origin_rule::center_left:   return point{0,     h / 2};
        case sprite_origin_rule::center:        return point{w / 2, h / 2};
        case sprite_origin_rule::center_right:  return point{w,     h / 2};
        case sprite_origin_rule::bottom_left:   return point{0,     h};
        case sprite_origin_rule::bottom_center: return point{w / 2, h};
        case sprite_origin_rule::bottom_right:  return point{w,     h};
        }
        return point{0, 0};
    }

    std::vector <sprite_visual_def> expand_grid(const sprite_grid& grid, dim image_size) {
        std::vector <sprite_visual_def> out;
        if (grid.cell_w == 0 || grid.cell_h == 0) {
            return out;
        }

        // Derive columns/count from the image the way a uniform tileset does: net of
        // margin, one stride per cell (+spacing).
        const unsigned iw = static_cast <unsigned>(image_size.width);
        const unsigned ih = static_cast <unsigned>(image_size.height);
        const unsigned two_margin = grid.margin * 2;

        unsigned columns = grid.columns;
        if (columns == 0 && iw > two_margin) {
            columns = (iw - two_margin + grid.spacing) / (grid.cell_w + grid.spacing);
        }
        unsigned count = grid.count;
        if (count == 0 && columns > 0 && ih > two_margin) {
            const unsigned rows = (ih - two_margin + grid.spacing) / (grid.cell_h + grid.spacing);
            count = columns * rows;
        }
        if (columns == 0 || count == 0) {
            return out;
        }

        const point origin = origin_for(grid.origin,
                                        dim{static_cast <int>(grid.cell_w), static_cast <int>(grid.cell_h)});
        out.reserve(count);
        for (unsigned i = 0; i < count; ++i) {
            const unsigned col = i % columns;
            const unsigned row = i / columns;
            sprite_visual_def v;
            v.name = std::to_string(i);
            v.src = rect{
                static_cast <int>(grid.margin + col * (grid.cell_w + grid.spacing)),
                static_cast <int>(grid.margin + row * (grid.cell_h + grid.spacing)),
                static_cast <int>(grid.cell_w),
                static_cast <int>(grid.cell_h)
            };
            v.origin = origin; // untrimmed cells: pivot from the rule, no trim
            out.push_back(std::move(v));
        }
        return out;
    }

    point baked_visual_origin(const sprite_visual_def& v) noexcept {
        const point t = v.trim_offset.value_or(point{0, 0});
        return point{v.origin.x - t.x, v.origin.y - t.y};
    }
}
