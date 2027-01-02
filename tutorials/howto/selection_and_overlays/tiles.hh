//
// What the recipes of How-to > Selection and overlays share: from a render position to a tile
// of the map and back, through the camera, and what a step onto a tile costs.
//

#pragma once

#include <neutrino/coordinates.hh>
#include <neutrino/video/painter.hh>

#include <map.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

struct tile_pos {
    int col, row;

    friend bool operator==(tile_pos, tile_pos) = default;
};

// The tile under a render position, or nothing off the map.
[[nodiscard]] inline std::optional <tile_pos> tile_at(neutrino::render_pos p, const tile_map& map,
                                                      const neutrino::camera& cam) {
    const neutrino::world_pos w = neutrino::to_world_coords(p, cam);
    const int col = static_cast <int>(std::floor(w.x / tile));
    const int row = static_cast <int>(std::floor(w.y / tile));
    if (col < 0 || row < 0 || col >= map.cols || row >= map.rows) {
        return std::nullopt;
    }
    return tile_pos{col, row};
}

// A block of tiles in the world: the shape calls draw it through the camera.
[[nodiscard]] inline neutrino::world_bounds tile_bounds(tile_pos t, int across = 1) {
    const neutrino::world_pos at{static_cast <float>(t.col * tile), static_cast <float>(t.row * tile)};
    const float side = static_cast <float>(across * tile);
    return {at, {at.x + side, at.y + side}};
}

// Where a block of tiles is on screen: its world square through the camera.
[[nodiscard]] inline neutrino::render_rect tiles_on_screen(tile_pos t, const neutrino::camera& cam, int across = 1) {
    const neutrino::render_pos at = neutrino::to_render_coords(
        neutrino::world_pos{static_cast <float>(t.col * tile), static_cast <float>(t.row * tile)}, cam);
    const float side = static_cast <float>(across * tile) * cam.zoom;
    return {at.x, at.y, side, side};
}

// The centre of a tile on screen.
[[nodiscard]] inline neutrino::render_pos tile_centre(tile_pos t, const neutrino::camera& cam) {
    const neutrino::render_rect r = tiles_on_screen(t, cam);
    return {r.x + r.w / 2.0f, r.y + r.h / 2.0f};
}

// What a step onto a tile costs; 0: it cannot be entered.
[[nodiscard]] inline int move_cost(terrain t) {
    static constexpr std::array <int, 5> cost{0, 1, 2, 2, 3};
    return cost[static_cast <std::size_t>(t)];
}
