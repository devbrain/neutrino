//
// Neutrino How-to Recipe 41: Highlight the tile under the mouse
//
// The map at twice its size. The tile under the mouse is lit: a translucent white fill at its
// world area, and a white outline one render pixel wide round it. A label names its column, its
// row and its terrain.
//
// Controls: the mouse points at a tile, Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <map.hh>
#include <tutorials.hh>

#include "tiles.hh"

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>

namespace {
    // The terrains' names, in the order of the enum.
    constexpr std::array <const char*, 5> terrain_names{"water", "grass", "forest", "hills", "mountains"};

    class hover_scene : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_hover = in.pointer().on_screen ? tile_at(in.pointer().render, m_map, m_cam) : std::nullopt;
            }

            void render() override {
                draw_map(m_map, m_terrain, m_cam);
                if (m_hover) {
                    neutrino::draw_rect_fill(tile_bounds(*m_hover), neutrino::color{255, 255, 255, 70});
                    neutrino::draw_rect(tiles_on_screen(*m_hover, m_cam), neutrino::colors::white);

                    const terrain under = m_map.at(m_hover->col, m_hover->row);
                    const std::string label = std::to_string(m_hover->col) + ", " + std::to_string(m_hover->row) +
                                              ": " + terrain_names[static_cast <std::size_t>(under)];
                    neutrino::draw_rect_fill(neutrino::rect{8, 8, 160, 20}, neutrino::color{0, 0, 0, 170});
                    neutrino::draw_text(neutrino::point{14, 14}, label, m_font);
                }
            }

        private:
            tile_map m_map = make_map(96, 64);
            neutrino::atlas m_terrain =
                neutrino::atlas::create(terrain_pictures(), neutrino::atlas_texture_format::rgba,
                                        neutrino::texture_filter::nearest, terrain_pictures);
            neutrino::camera m_cam{.target = {800.0f, 330.0f}, .zoom = 2.0f};
            std::optional <tile_pos> m_hover;
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    };

    const tutorials::registration card{{
        .part = 41,
        .title = "Light the tile under the mouse",
        .summary = "The tile lit, its column, row and terrain shown",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <hover_scene>(); }}};
}
