//
// The map of How-to > Maps: a generated island world, its pictures, and the tiles in view.
//

#include "map.hh"

#include <neutrino/program_folder.hh>
#include <neutrino/video/image.hh>

#include <cmath>

namespace {
    // A value in 0..1 for each whole (x, y) and seed, the same on every run.
    [[nodiscard]] float lattice(int x, int y, std::uint32_t seed) {
        std::uint32_t v = static_cast <std::uint32_t>(x) * 374761393u + static_cast <std::uint32_t>(y) * 668265263u
                          + seed * 2246822519u;
        v = (v ^ (v >> 13)) * 1274126177u;
        return static_cast <float>((v ^ (v >> 16)) & 0xffffu) / 65535.0f;
    }

    // The lattice's values blended smoothly between the whole positions round (x, y).
    [[nodiscard]] float smooth(float x, float y, std::uint32_t seed) {
        const float x0 = std::floor(x);
        const float y0 = std::floor(y);
        float fx = x - x0;
        float fy = y - y0;
        fx = fx * fx * (3.0f - 2.0f * fx);
        fy = fy * fy * (3.0f - 2.0f * fy);
        const int ix = static_cast <int>(x0);
        const int iy = static_cast <int>(y0);
        const float top = std::lerp(lattice(ix, iy, seed), lattice(ix + 1, iy, seed), fx);
        const float bottom = std::lerp(lattice(ix, iy + 1, seed), lattice(ix + 1, iy + 1, seed), fx);
        return std::lerp(top, bottom, fy);
    }

    // How high the land is at a tile: broad swells, smaller hills and a little roughness.
    [[nodiscard]] float elevation(int c, int r) {
        const float x = static_cast <float>(c);
        const float y = static_cast <float>(r);
        return 0.6f * smooth(x / 14.0f, y / 14.0f, 1) + 0.3f * smooth(x / 6.0f, y / 6.0f, 2)
               + 0.1f * smooth(x / 2.5f, y / 2.5f, 3);
    }

    // Where the woods grow on the plains.
    [[nodiscard]] float woods(int c, int r) {
        const float x = static_cast <float>(c);
        const float y = static_cast <float>(r);
        return 0.7f * smooth(x / 7.0f, y / 7.0f, 4) + 0.3f * smooth(x / 3.0f, y / 3.0f, 5);
    }
}

tile_map make_map(int cols, int rows) {
    tile_map map{.cols = cols, .rows = rows, .cells = {}};
    map.cells.reserve(static_cast <std::size_t>(cols * rows));
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const float e = elevation(c, r);
            map.cells.push_back(e < 0.40f ? terrain::water
                                : e > 0.70f ? terrain::mountains
                                : e > 0.62f ? terrain::hills
                                : woods(c, r) > 0.58f ? terrain::forest
                                : terrain::grass);
        }
    }
    return map;
}

neutrino::image_atlas terrain_pictures() {
    const neutrino::image sheet = neutrino::load_image(neutrino::program_folder() / "assets" / "terrain.png");
    return neutrino::build_atlas(neutrino::slice_grid(sheet, {.cell = {tile, tile}}));
}

tile_span visible_tiles(const tile_map& map, const neutrino::camera& cam) {
    const neutrino::world_bounds shown = neutrino::visible_world_bounds(cam);
    // The first tile holds the view's near edge; the last is the one before its far edge, so a
    // view that ends on a tile's edge leaves that tile out.
    const auto first = [](float w) { return static_cast <int>(std::floor(w / tile)); };
    const auto last = [](float w) { return static_cast <int>(std::ceil(w / tile)) - 1; };
    return {std::max(0, first(shown.min.x)), std::max(0, first(shown.min.y)),
            std::min(map.cols - 1, last(shown.max.x)), std::min(map.rows - 1, last(shown.max.y))};
}

void draw_map(const tile_map& map, const neutrino::atlas& pictures, const neutrino::camera& cam) {
    neutrino::set_camera(cam);
    const tile_span span = visible_tiles(map, cam);
    for (int r = span.r0; r <= span.r1; ++r) {
        for (int c = span.c0; c <= span.c1; ++c) {
            const neutrino::world_pos at{static_cast <float>(c * tile), static_cast <float>(r * tile)};
            neutrino::draw_picture(at, pictures.address(static_cast <std::size_t>(map.at(c, r))));
        }
    }
}
