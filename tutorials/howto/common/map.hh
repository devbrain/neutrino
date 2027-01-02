//
// The map the recipes of How-to > Maps and How-to > Selection and overlays draw: a grid of
// terrain, one byte per tile, its pictures, and the tiles a camera shows.
//

#pragma once

#include <neutrino/video/atlas.hh>
#include <neutrino/video/painter.hh>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

enum class terrain : std::uint8_t { water, grass, forest, hills, mountains };

constexpr int tile = 16;    // world pixels per tile

struct tile_map {
    int cols = 0;
    int rows = 0;
    std::vector <terrain> cells;    // row by row

    [[nodiscard]] terrain at(int c, int r) const {
        return cells[static_cast <std::size_t>(r * cols + c)];
    }
    [[nodiscard]] float width() const {
        return static_cast <float>(cols * tile);
    }
    [[nodiscard]] float height() const {
        return static_cast <float>(rows * tile);
    }
};

// The game's own: a generator, or a loader of its map files.
[[nodiscard]] tile_map make_map(int cols, int rows);

// One 16 x 16 picture per terrain, in the order of the enum.
[[nodiscard]] neutrino::image_atlas terrain_pictures();

// The columns and rows a camera shows, inside the map: first and last, both included.
struct tile_span {
    int c0, r0, c1, r1;

    [[nodiscard]] int count() const {
        return std::max(0, c1 - c0 + 1) * std::max(0, r1 - r0 + 1);
    }
};

[[nodiscard]] tile_span visible_tiles(const tile_map& map, const neutrino::camera& cam);

// Sets the camera and draws the tiles it shows.
void draw_map(const tile_map& map, const neutrino::atlas& pictures, const neutrino::camera& cam);
