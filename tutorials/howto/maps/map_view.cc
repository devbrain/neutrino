//
// Neutrino How-to Recipe 31: Draw a Tile Map Bigger Than the Screen
//
// A map of 96 x 64 tiles, 1536 x 1024 world pixels, seen through a camera at zoom 1.5: a tile
// is 24 render units wide. Only the tiles the camera shows are drawn, and a label says how
// many that is. The map, its pictures and the drawing of the tiles in view are in map.hh.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <map.hh>
#include <tutorials.hh>

#include <memory>
#include <string>

namespace {
    class map_view_scene : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                }
            }

            void render() override {
                draw_map(m_map, m_terrain, m_cam);

                const std::string drawn = "tiles drawn: " + std::to_string(visible_tiles(m_map, m_cam).count()) +
                                          " of " + std::to_string(m_map.cols * m_map.rows);
                neutrino::draw_rect_fill(neutrino::rect{8, 8, 204, 20}, neutrino::color{0, 0, 0, 170});
                neutrino::draw_text(neutrino::point{14, 14}, drawn, m_font);
            }

        private:
            tile_map m_map = make_map(96, 64);
            neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                                neutrino::atlas_texture_format::rgba,
                                                                neutrino::texture_filter::nearest, terrain_pictures);
            neutrino::camera m_cam{.target = {280.0f, 440.0f}, .zoom = 1.5f};
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    };

    const tutorials::registration card{{
        .part = 31,
        .title = "Draw a map many screens wide",
        .summary = "Only the tiles in view are drawn, and counted",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <map_view_scene>(); }}};
}
