//
// The world of two recipes of How-to > HUD and text, the damage numbers and the name plates:
// creatures of the tutorials' sprite sheet on a strip of grass, seen through a camera.
//

#pragma once

#include <neutrino/program_folder.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/image.hh>
#include <neutrino/video/painter.hh>

#include "screen.hh"

#include <array>

namespace hud_and_text {
    // Three pictures of the sheet, held by their feet: a ghost, a pumpkin, a berry.
    [[nodiscard]] inline neutrino::image_atlas creature_pictures() {
        const neutrino::image sheet =
            neutrino::load_image(neutrino::program_folder() / "assets" / "arcade_platformer.png");
        const std::array <neutrino::rect, 3> cells{{{96, 0, 16, 16}, {144, 0, 16, 16}, {144, 64, 16, 16}}};
        return neutrino::build_atlas(neutrino::slice_image(sheet, cells, neutrino::anchor::bottom_centre));
    }

    [[nodiscard]] inline neutrino::atlas load_creatures() {
        return neutrino::atlas::create(creature_pictures(), neutrino::atlas_texture_format::automatic,
                                       neutrino::texture_filter::nearest, creature_pictures);
    }

    inline constexpr float ground_y = 200.0f;   // world pixels

    // The grass from the ground line down, where the camera shows it.
    inline void draw_ground(const neutrino::camera& cam) {
        const neutrino::render_pos top = neutrino::to_render_coords(neutrino::world_pos{0.0f, ground_y}, cam);
        neutrino::draw_rect_fill(neutrino::render_rect{0.0f, top.y, static_cast <float>(screen_w), screen_h - top.y},
                                 neutrino::color{70, 110, 60});
        neutrino::draw_rect_fill(neutrino::render_rect{0.0f, top.y, static_cast <float>(screen_w), 4.0f},
                                 neutrino::color{120, 180, 90});
    }
}
