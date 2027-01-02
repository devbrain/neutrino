//
// What the recipes of How-to > Effects share: the screen they draw on, and the stage most of
// them draw, a sky over the ground with four crates and a sun.
//

#pragma once

#include <neutrino/geometry_types.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter/primitives.hh>

namespace effects {
    // The screen in render units: the logical size the launcher's window scales up.
    inline constexpr int screen_w = 640;
    inline constexpr int screen_h = 360;
    inline constexpr neutrino::rect screen{0, 0, screen_w, screen_h};

    inline constexpr neutrino::color sky{70, 110, 160};

    // The stage: the sky, the ground, four crates standing on it, and a sun low in front of them.
    inline void draw_stage() {
        neutrino::draw_rect_fill(screen, sky);
        neutrino::draw_rect_fill(neutrino::rect{0, 280, screen_w, 80}, neutrino::color{60, 120, 60});
        for (int i = 0; i < 4; ++i) {
            const neutrino::rect crate{40 + 150 * i, 232, 48, 48};
            neutrino::draw_rect_fill(crate, neutrino::color{145, 95, 50});
            neutrino::draw_rect(crate, neutrino::color{90, 58, 30});
        }
        neutrino::draw_circle_fill(neutrino::render_pos{330.0f, 250.0f}, 30.0f, neutrino::colors::gold);
    }
}
