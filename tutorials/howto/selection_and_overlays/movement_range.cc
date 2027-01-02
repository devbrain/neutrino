//
// Neutrino How-to Recipe 46: Tint a movement range
//
// A unit on the map at twice its size, and the tiles it can reach with 7 moves tinted blue. The
// tiles are drawn opaque into a layer of their own, whose opacity makes the whole range one
// even tint and makes it breathe; a layer above draws the range's border and the unit at full
// strength.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>

#include <map.hh>
#include <tutorials.hh>

#include "tiles.hh"

#include <cmath>
#include <cstddef>
#include <memory>
#include <queue>
#include <utility>
#include <vector>

namespace {
    // The tiles a unit at `from` reaches with `moves` to spend: Dijkstra over move_cost().
    [[nodiscard]] std::vector <bool> reachable(const tile_map& map, tile_pos from, int moves) {
        std::vector <int> best(map.cells.size(), moves + 1);
        using entry = std::pair <int, tile_pos>;   // moves spent, tile
        const auto later = [](const entry& a, const entry& b) { return a.first > b.first; };
        std::priority_queue <entry, std::vector <entry>, decltype(later)> open(later);
        best[static_cast <std::size_t>(from.row * map.cols + from.col)] = 0;
        open.push({0, from});
        while (!open.empty()) {
            const auto [spent, at] = open.top();
            open.pop();
            if (spent > best[static_cast <std::size_t>(at.row * map.cols + at.col)]) {
                continue;
            }
            for (const tile_pos step : {tile_pos{at.col + 1, at.row}, tile_pos{at.col - 1, at.row},
                                        tile_pos{at.col, at.row + 1}, tile_pos{at.col, at.row - 1}}) {
                if (step.col < 0 || step.row < 0 || step.col >= map.cols || step.row >= map.rows) {
                    continue;
                }
                const int cost = move_cost(map.at(step.col, step.row));
                const std::size_t i = static_cast <std::size_t>(step.row * map.cols + step.col);
                if (cost > 0 && spent + cost < best[i]) {
                    best[i] = spent + cost;
                    open.push({spent + cost, step});
                }
            }
        }
        std::vector <bool> out(best.size());
        for (std::size_t i = 0; i < best.size(); ++i) {
            out[i] = best[i] <= moves;
        }
        return out;
    }

    class range_scene : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
                // The tint breathes between 35 % and 55 %.
                style_of(m_range).opacity = 0.45f + 0.1f * std::sin(m_time * 3.0f);
            }

            void render() override {
                WITH_LAYER(m_world) {
                    draw_map(m_map, m_terrain, m_cam);
                }
                WITH_LAYER(m_range) {
                    // Opaque tiles: the layer's opacity makes the whole range one even tint.
                    for_each_reachable([](tile_pos t) {
                        neutrino::draw_rect_fill(tile_bounds(t), neutrino::color{40, 110, 255, 255});
                    });
                }
                WITH_LAYER(m_marks) {
                    // The range's border, at full strength: a line on each side that leads out of it.
                    for_each_reachable([this](tile_pos t) {
                        const neutrino::render_rect r = tiles_on_screen(t, m_cam);
                        const neutrino::color edge{160, 210, 255, 255};
                        if (!in_range({t.col, t.row - 1})) {
                            neutrino::draw_rect_fill(neutrino::render_rect{r.x, r.y, r.w, 2.0f}, edge);
                        }
                        if (!in_range({t.col, t.row + 1})) {
                            neutrino::draw_rect_fill(neutrino::render_rect{r.x, r.y + r.h - 2.0f, r.w, 2.0f}, edge);
                        }
                        if (!in_range({t.col - 1, t.row})) {
                            neutrino::draw_rect_fill(neutrino::render_rect{r.x, r.y, 2.0f, r.h}, edge);
                        }
                        if (!in_range({t.col + 1, t.row})) {
                            neutrino::draw_rect_fill(neutrino::render_rect{r.x + r.w - 2.0f, r.y, 2.0f, r.h}, edge);
                        }
                    });
                    const neutrino::render_rect r = tiles_on_screen(m_unit, m_cam);
                    const neutrino::render_rect body{r.x + 6, r.y + 6, r.w - 12, r.h - 12};
                    neutrino::draw_rect_fill(body, neutrino::color{240, 200, 60, 255});
                    neutrino::draw_rect(body, neutrino::colors::black);
                }
            }

        private:
            [[nodiscard]] bool in_range(tile_pos t) const {
                return t.col >= 0 && t.row >= 0 && t.col < m_map.cols && t.row < m_map.rows &&
                       m_reach[static_cast <std::size_t>(t.row * m_map.cols + t.col)];
            }

            // Calls f for each tile in range that the camera shows.
            template<typename F>
            void for_each_reachable(F f) const {
                const tile_span span = visible_tiles(m_map, m_cam);
                for (int r = span.r0; r <= span.r1; ++r) {
                    for (int c = span.c0; c <= span.c1; ++c) {
                        if (in_range({c, r})) {
                            f(tile_pos{c, r});
                        }
                    }
                }
            }

            neutrino::layer_id m_world = declare_layer();
            neutrino::layer_id m_range = declare_layer({.style = {.opacity = 0.45f}});
            neutrino::layer_id m_marks = declare_layer();

            tile_map m_map = make_map(96, 64);
            neutrino::atlas m_terrain =
                neutrino::atlas::create(terrain_pictures(), neutrino::atlas_texture_format::rgba,
                                        neutrino::texture_filter::nearest, terrain_pictures);
            neutrino::camera m_cam{.target = {712.0f, 328.0f}, .zoom = 2.0f};
            tile_pos m_unit{44, 21};
            std::vector <bool> m_reach = reachable(m_map, m_unit, 7);
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 46,
        .title = "Tint a movement range",
        .summary = "The reachable tiles in one even, breathing tint",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <range_scene>(); }}};
}
