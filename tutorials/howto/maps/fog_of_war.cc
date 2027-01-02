//
// Neutrino How-to Recipe 34: Cover the Map with Fog of War
//
// A scout walks a loop across the map of recipe 31, and the camera follows it. Tiles nobody has
// seen are black, tiles seen before are dimmed, and the tiles within six of the scout are
// clear. The fog is a streaming texture of one texel per tile, in map space: the camera places
// it each frame as one quad, and its pixels are written again only when the scout enters a new
// tile.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/texture.hh>

#include <map.hh>
#include <tutorials.hh>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace {
    enum class sight : std::uint8_t { unexplored, explored, visible };

    class fog_scene : public neutrino::base_scene {
        public:
            void on_enter() override {
                // One texel per tile, written by the CPU.
                m_fog = neutrino::texture::create(neutrino::dim{m_map.cols, m_map.rows},
                                                  neutrino::texture_access::streaming);
                if (m_fog) {
                    m_fog->on_lost([this](neutrino::texture& t) { upload_fog(t); });
                }
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
                // The scout walks a loop across the map; the camera follows it.
                m_scout = neutrino::world_pos{760.0f + 330.0f * std::cos(m_time * 0.35f),
                                              520.0f + 220.0f * std::sin(m_time * 0.35f)};
                m_cam.target = m_scout;
                const int col = static_cast <int>(m_scout.x) / tile;
                const int row = static_cast <int>(m_scout.y) / tile;
                if (col != m_scout_col || row != m_scout_row) {
                    m_scout_col = col;
                    m_scout_row = row;
                    reveal_around(col, row, 6);
                }
            }

            void render() override {
                if (m_fog && m_fog_changed) {
                    upload_fog(*m_fog);
                    m_fog_changed = false;
                }
                draw_map(m_map, m_terrain, m_cam);
                // The scout: in world pixels, through the camera.
                neutrino::draw_circle_fill(m_scout, 6.0f, neutrino::colors::black);
                neutrino::draw_circle_fill(m_scout, 4.0f, neutrino::colors::gold);

                // The fog is in map space; the camera places it, so it moves with the map and is
                // never redrawn for a scroll.
                if (m_fog) {
                    const neutrino::render_pos origin =
                        neutrino::to_render_coords(neutrino::world_pos{0.0f, 0.0f}, m_cam);
                    neutrino::draw_texture(*m_fog, neutrino::render_rect{origin.x, origin.y, m_map.width() * m_cam.zoom,
                                                                         m_map.height() * m_cam.zoom});
                }
            }

        private:
            // What was visible is now only explored; the tiles near (col, row) are visible.
            void reveal_around(int col, int row, int radius) {
                for (sight& s : m_sight) {
                    if (s == sight::visible) {
                        s = sight::explored;
                    }
                }
                for (int r = std::max(0, row - radius); r <= std::min(m_map.rows - 1, row + radius); ++r) {
                    for (int c = std::max(0, col - radius); c <= std::min(m_map.cols - 1, col + radius); ++c) {
                        if ((c - col) * (c - col) + (r - row) * (r - row) <= radius * radius) {
                            m_sight[static_cast <std::size_t>(r * m_map.cols + c)] = sight::visible;
                        }
                    }
                }
                m_fog_changed = true;
            }

            void upload_fog(neutrino::texture& t) const {
                std::vector <std::uint32_t> pixels(m_sight.size());
                for (std::size_t i = 0; i < m_sight.size(); ++i) {
                    std::uint8_t alpha = 0;     // visible
                    if (m_sight[i] == sight::unexplored) {
                        alpha = 255;
                    } else if (m_sight[i] == sight::explored) {
                        alpha = 150;
                    }
                    pixels[i] = neutrino::to_rgba32(neutrino::color{0, 0, 0, alpha});
                }
                t.update(pixels);
            }

            tile_map m_map = make_map(96, 64);
            neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                                neutrino::atlas_texture_format::rgba,
                                                                neutrino::texture_filter::nearest, terrain_pictures);
            std::vector <sight> m_sight = std::vector <sight>(m_map.cells.size(), sight::unexplored);
            std::optional <neutrino::texture> m_fog;
            bool m_fog_changed = true;
            neutrino::world_pos m_scout{};
            int m_scout_col = -1;
            int m_scout_row = -1;
            neutrino::camera m_cam{.zoom = 1.0f};
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 34,
        .title = "Cover the map with fog of war",
        .summary = "Unexplored black, explored dim, round a scout",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <fog_scene>(); }}};
}
