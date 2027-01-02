//
// The tiles the low-resolution world and the split screen draw: the tutorials' sprite sheet cut
// into 16 x 16 pictures, and the cells of it they use.
//

#pragma once

#include <neutrino/program_folder.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/image.hh>

#include <cstddef>

namespace tiles {
    // Cells of the sheet, row by row: 22 to a row.
    constexpr std::size_t ghost_tile = 6;        // a small blue ghost
    constexpr std::size_t creature_tile = 9;     // an orange creature
    constexpr std::size_t grass_tile = 80;       // grass over a strip of earth
    constexpr std::size_t dirt_tile = 124;       // earth
    constexpr std::size_t water_tile = 128;
    constexpr std::size_t coin_tile = 158;
    constexpr std::size_t red_gem_tile = 185;    // a gem block
    constexpr std::size_t blue_gem_tile = 209;

    [[nodiscard]] inline neutrino::image_atlas tile_pictures() {
        return neutrino::build_atlas(neutrino::slice_grid(
            neutrino::load_image(neutrino::program_folder() / "assets" / "arcade_platformer.png"), {.cell = {16, 16}}));
    }

    // tile_pictures() makes the atlas again if the GPU loses it.
    [[nodiscard]] inline neutrino::atlas load_tiles() {
        return neutrino::atlas::create(tile_pictures(), neutrino::atlas_texture_format::rgba,
                                       neutrino::texture_filter::nearest, tile_pictures);
    }
}
