//
// Neutrino How-to Recipe 37: Pick Coast Tiles from the Neighbours
//
// The map of recipe 31 at zoom 2, with a beach on every side of a water tile that touches
// land. Each water tile has a mask of four bits, one per side with land (north 1, east 2,
// south 4, west 8), worked out once when the map is made; the mask is the address of its
// coast picture on a sheet of sixteen, and 0 is open water.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/program_folder.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/image.hh>
#include <neutrino/video/painter.hh>

#include <map.hh>
#include <tutorials.hh>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace {
    // The coast picture of each water tile: a bit for each side with land, N 1, E 2, S 4, W 8.
    [[nodiscard]] std::vector <std::uint8_t> coast_masks(const tile_map& map) {
        const auto land = [&](int c, int r) {
            return c >= 0 && r >= 0 && c < map.cols && r < map.rows && map.at(c, r) != terrain::water;
        };
        std::vector <std::uint8_t> masks(map.cells.size(), 0);
        for (int r = 0; r < map.rows; ++r) {
            for (int c = 0; c < map.cols; ++c) {
                if (!land(c, r)) {
                    masks[static_cast <std::size_t>(r * map.cols + c)] = static_cast <std::uint8_t>(
                        (land(c, r - 1) ? 1 : 0) | (land(c + 1, r) ? 2 : 0) | (land(c, r + 1) ? 4 : 0) |
                        (land(c - 1, r) ? 8 : 0));
                }
            }
        }
        return masks;
    }

    [[nodiscard]] neutrino::image_atlas coast_pictures() {
        const neutrino::image sheet = neutrino::load_image(neutrino::program_folder() / "assets" / "coasts.png");
        return neutrino::build_atlas(neutrino::slice_grid(sheet, {.cell = {tile, tile}}));
    }

    class coasts_scene : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                }
            }

            void render() override {
                neutrino::set_camera(m_cam);
                const tile_span span = visible_tiles(m_map, m_cam);
                for (int r = span.r0; r <= span.r1; ++r) {
                    for (int c = span.c0; c <= span.c1; ++c) {
                        const neutrino::world_pos at{static_cast <float>(c * tile), static_cast <float>(r * tile)};
                        const std::uint8_t mask = m_coast[static_cast <std::size_t>(r * m_map.cols + c)];
                        if (mask != 0) {
                            neutrino::draw_picture(at, m_coasts.address(mask));
                        } else {
                            neutrino::draw_picture(at, m_terrain.address(static_cast <std::size_t>(m_map.at(c, r))));
                        }
                    }
                }
            }

        private:
            tile_map m_map = make_map(96, 64);
            std::vector <std::uint8_t> m_coast = coast_masks(m_map);
            neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                                neutrino::atlas_texture_format::rgba,
                                                                neutrino::texture_filter::nearest, terrain_pictures);
            neutrino::atlas m_coasts = neutrino::atlas::create(coast_pictures(), neutrino::atlas_texture_format::rgba,
                                                               neutrino::texture_filter::nearest, coast_pictures);
            neutrino::camera m_cam{.target = {1000.0f, 640.0f}, .zoom = 2.0f};
    };

    const tutorials::registration card{{
        .part = 37,
        .title = "Pick coast tiles by neighbours",
        .summary = "Beaches picked by a mask of the land around",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <coasts_scene>(); }}};
}
