//
// Neutrino How-to Recipe 45: Show a movement path
//
// Two units on the map at twice its size. The first one's path runs to the tile under the
// mouse, as numbered beads with the moves spent so far: white while the unit's 8 moves pay for
// the step, red past them. The second unit has a fixed path, drawn as arrows from tile to tile.
//
// Controls: the mouse points at the first unit's goal, Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <map.hh>
#include <tutorials.hh>

#include "tiles.hh"

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace {
    // Beads on the path's tiles, each with the moves spent so far; white while the unit can pay,
    // red past that. path[0] is where the unit stands.
    void draw_path_beads(std::span <const tile_pos> path, const tile_map& map, const neutrino::camera& cam,
                         int moves, neutrino::font_id font) {
        std::vector <neutrino::render_pos> centres;
        for (tile_pos t : path) {
            centres.push_back(tile_centre(t, cam));
        }
        neutrino::draw_polyline(centres, {.width = 3.0f,
                                          .width_gradient = {neutrino::color{0, 0, 0, 140}},
                                          .corners = neutrino::line_corner::round});

        int spent = 0;
        for (std::size_t i = 1; i < path.size(); ++i) {
            spent += move_cost(map.at(path[i].col, path[i].row));
            const neutrino::color bead = spent <= moves ? neutrino::colors::white : neutrino::color{235, 70, 60, 255};
            neutrino::draw_circle_fill(centres[i], 10.0f, neutrino::colors::black);
            neutrino::draw_circle_fill(centres[i], 9.0f, bead);
            const neutrino::point text{static_cast <int>(centres[i].x), static_cast <int>(centres[i].y) - 3};
            neutrino::draw_text(text, std::to_string(spent), font,
                                {.color = neutrino::colors::black, .align = neutrino::text_align::center});
        }
    }

    // The same path as arrows from tile to tile.
    void draw_path_arrows(std::span <const tile_pos> path, const neutrino::camera& cam) {
        for (std::size_t i = 1; i < path.size(); ++i) {
            const neutrino::render_pos from = tile_centre(path[i - 1], cam);
            const neutrino::render_pos to = tile_centre(path[i], cam);
            // Start and stop short of the centres, so arrows in a row do not touch.
            const float dx = (to.x - from.x) * 0.2f;
            const float dy = (to.y - from.y) * 0.2f;
            const neutrino::render_pos start{from.x + dx, from.y + dy};
            const neutrino::render_pos end{to.x - dx, to.y - dy};
            neutrino::draw_arrow(start, end, 7.0f, 30.0f, 2.0f, neutrino::colors::yellow);
        }
    }

    // A stand-in for the game's path finder: diagonal steps, then straight ones.
    [[nodiscard]] std::vector <tile_pos> straight_path(tile_pos from, tile_pos to) {
        std::vector <tile_pos> path{from};
        tile_pos at = from;
        while (at != to) {
            at.col += (to.col > at.col) - (to.col < at.col);
            at.row += (to.row > at.row) - (to.row < at.row);
            path.push_back(at);
        }
        return path;
    }

    class path_scene : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                if (!in.pointer().on_screen) {
                    return;                                      // no mouse, or a scene covers this one
                }
                const std::optional <tile_pos> target = tile_at(in.pointer().render, m_map, m_cam);
                if (target && target != m_target) {              // only when the mouse enters another tile
                    m_target = target;
                    m_path = straight_path(m_unit, *target);
                }
            }

            void render() override {
                draw_map(m_map, m_terrain, m_cam);
                draw_path_beads(m_path, m_map, m_cam, 8, m_font);
                draw_path_arrows(m_other_path, m_cam);
                draw_unit(m_unit);
                draw_unit(m_other_path.front());
            }

        private:
            void draw_unit(tile_pos t) const {
                const neutrino::render_rect r = tiles_on_screen(t, m_cam);
                const neutrino::render_rect body{r.x + 6, r.y + 6, r.w - 12, r.h - 12};
                neutrino::draw_rect_fill(body, neutrino::color{70, 120, 240, 255});
                neutrino::draw_rect(body, neutrino::colors::black);
            }

            tile_map m_map = make_map(96, 64);
            neutrino::atlas m_terrain =
                neutrino::atlas::create(terrain_pictures(), neutrino::atlas_texture_format::rgba,
                                        neutrino::texture_filter::nearest, terrain_pictures);
            neutrino::camera m_cam{.target = {800.0f, 330.0f}, .zoom = 2.0f};
            tile_pos m_unit{41, 24};
            std::optional <tile_pos> m_target;
            std::vector <tile_pos> m_path{m_unit};
            std::vector <tile_pos> m_other_path = straight_path({58, 24}, {54, 20});
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    };

    const tutorials::registration card{{
        .part = 45,
        .title = "Show a movement path",
        .summary = "Numbered beads with the moves spent, or arrows",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <path_scene>(); }}};
}
