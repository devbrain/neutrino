//
// How-to > Panels and menus: what the recipes share. The screen they draw on, Windows 3.1's
// colours, over() for the pointer, and draw_bevel() for raised and sunken edges.
//

#pragma once

#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter.hh>

namespace panels {
    // The screen every recipe draws on, in render units.
    inline constexpr int screen_w = 640;
    inline constexpr int screen_h = 360;

    // Windows 3.1's colours.
    inline constexpr neutrino::color face{192, 192, 192};
    inline constexpr neutrino::color light{255, 255, 255};
    inline constexpr neutrino::color shade{128, 128, 128};
    inline constexpr neutrino::color black{0, 0, 0};
    inline constexpr neutrino::color navy{0, 0, 128};
    inline constexpr neutrino::color desktop{0, 128, 128};

    // Whether the pointer at `p` is over `r`.
    [[nodiscard]] inline bool over(neutrino::rect r, neutrino::render_pos p) {
        return p.x >= r.x && p.x < r.x + r.w && p.y >= r.y && p.y < r.y + r.h;
    }

    // `depth` pixels of bevel inside `r`: `top_left` along the top and left edges,
    // `bottom_right` along the bottom and right. Raised: light, then dark; sunken: swapped.
    inline void draw_bevel(neutrino::rect r, int depth, neutrino::color top_left, neutrino::color bottom_right) {
        for (int i = 0; i < depth; ++i) {
            const int x0 = r.x + i;
            const int y0 = r.y + i;
            const int x1 = r.x + r.w - 1 - i;
            const int y1 = r.y + r.h - 1 - i;
            neutrino::draw_line(x0, y0, x1 - 1, y0, top_left);       // top
            neutrino::draw_line(x0, y0, x0, y1 - 1, top_left);       // left
            neutrino::draw_line(x0, y1, x1, y1, bottom_right);       // bottom
            neutrino::draw_line(x1, y0, x1, y1, bottom_right);       // right
        }
    }
}
