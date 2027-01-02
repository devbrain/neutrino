//
// Neutrino How-to Recipe 33: Add a Minimap
//
// The map of recipe 31 with a minimap in the bottom-right corner. The terrain is baked once into
// a target texture, two texels per tile, and drawn each frame as one texture; the cities pulse
// over it in their owners' colours, and a white rectangle shows what the main view shows. A
// click on the minimap, or a drag over it, moves the view there.
//
// Controls: click or drag on the minimap, Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/texture.hh>

#include <map.hh>
#include <tutorials.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

namespace {
    // Where the minimap is on screen and how it maps the world: drawing and clicks both use it.
    struct minimap_geometry {
        neutrino::rect place;   // render units
        float scale;            // render units per world unit

        [[nodiscard]] neutrino::render_pos to_screen(neutrino::world_pos p) const {
            return {static_cast <float>(place.x) + p.x * scale, static_cast <float>(place.y) + p.y * scale};
        }
        [[nodiscard]] neutrino::world_pos to_world(neutrino::render_pos p) const {
            return {(p.x - static_cast <float>(place.x)) / scale, (p.y - static_cast <float>(place.y)) / scale};
        }
        [[nodiscard]] bool contains(neutrino::render_pos p) const {
            return p.x >= static_cast <float>(place.x) && p.x < static_cast <float>(place.x + place.w) &&
                   p.y >= static_cast <float>(place.y) && p.y < static_cast <float>(place.y + place.h);
        }
    };

    struct city {
        int col, row;
        neutrino::color owner;
    };

    // One colour per terrain, for the minimap, picked from its picture: the water, the grass, a
    // tree, a hill, a mountain.
    constexpr std::array <neutrino::color, 5> terrain_colour{{
        {38, 84, 176, 255}, {72, 148, 58, 255}, {26, 88, 42, 255}, {156, 118, 72, 255}, {132, 132, 142, 255},
    }};

    class minimap_scene : public neutrino::base_scene {
        public:
            void on_enter() override {
                // Two texels per tile: the whole map, baked once.
                m_minimap = neutrino::texture::create(neutrino::dim{m_map.cols * 2, m_map.rows * 2},
                                                      neutrino::texture_access::target);
                if (m_minimap) {
                    bake_minimap(*m_minimap);
                    m_minimap->on_lost([this](neutrino::texture& t) { bake_minimap(t); });
                }
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
                // A click on the minimap, or a drag over it, centres the view there.
                const neutrino::render_pos mouse = in.pointer().render;
                if (in.held(neutrino::mouse_button::left) && m_geometry.contains(mouse)) {
                    m_cam.target = m_geometry.to_world(mouse);
                }
            }

            void render() override {
                draw_map(m_map, m_terrain, m_cam);
                for (const city& c : m_cities) {
                    draw_city_marker(c);
                }
                draw_minimap();
            }

        private:
            void bake_minimap(neutrino::texture& t) const {
                t.compose([this] {
                    for (int r = 0; r < m_map.rows; ++r) {
                        for (int c = 0; c < m_map.cols; ++c) {
                            neutrino::draw_rect_fill(neutrino::rect{c * 2, r * 2, 2, 2},
                                                     terrain_colour[static_cast <std::size_t>(m_map.at(c, r))]);
                        }
                    }
                });
            }

            void draw_minimap() const {
                if (!m_minimap) {
                    return;
                }
                const neutrino::rect& place = m_geometry.place;
                neutrino::draw_rect_fill(neutrino::rect{place.x - 3, place.y - 3, place.w + 6, place.h + 6},
                                         neutrino::colors::black);
                neutrino::draw_texture(*m_minimap, place);

                // Live things over the baked terrain: the cities, pulsing in their owners' colours.
                for (const city& c : m_cities) {
                    const float pulse = 0.75f + 0.25f * std::sin(m_time * 4.0f + static_cast <float>(c.col));
                    const neutrino::render_pos at = m_geometry.to_screen(
                        neutrino::world_pos{static_cast <float>(c.col * tile), static_cast <float>(c.row * tile)});
                    neutrino::draw_rect_fill(neutrino::render_rect{at.x, at.y, 4.0f, 4.0f},
                                             c.owner * pulse);
                }

                // What the camera shows, as a rectangle, cut to the minimap by the clip.
                const neutrino::world_bounds shown = neutrino::visible_world_bounds(m_cam);
                const neutrino::render_pos a = m_geometry.to_screen(shown.min);
                const neutrino::render_pos b = m_geometry.to_screen(shown.max);
                neutrino::painter_state s = neutrino::get_painter_state();
                s.clip = place;
                WITH_STATE(s) {
                    neutrino::draw_rect(neutrino::render_rect{a.x, a.y, b.x - a.x, b.y - a.y}, neutrino::colors::white);
                }
            }

            void draw_city_marker(const city& c) const {
                // A city two tiles square, drawn here as a plain block 4 world pixels inside its
                // tiles. At world bounds, through the camera draw_map set.
                const float x = static_cast <float>(c.col * tile);
                const float y = static_cast <float>(c.row * tile);
                const neutrino::world_bounds block{{x + 4.0f, y + 4.0f},
                                                   {x + 2.0f * tile - 4.0f, y + 2.0f * tile - 4.0f}};
                neutrino::draw_rect_fill(block, c.owner);
                neutrino::draw_rect(block, neutrino::colors::black);
            }

            tile_map m_map = make_map(96, 64);
            neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                                neutrino::atlas_texture_format::rgba,
                                                                neutrino::texture_filter::nearest, terrain_pictures);
            std::vector <city> m_cities{{22, 17, {220, 50, 40, 255}}, {6, 52, {220, 50, 40, 255}},
                                        {44, 15, {60, 110, 230, 255}}, {86, 8, {60, 110, 230, 255}},
                                        {30, 31, {240, 200, 40, 255}}, {72, 38, {240, 200, 40, 255}}};
            neutrino::camera m_cam{.target = {500.0f, 400.0f}};
            minimap_geometry m_geometry{{440, 224, 192, 128}, 2.0f / tile};
            std::optional <neutrino::texture> m_minimap;
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 33,
        .title = "Add a minimap",
        .summary = "The whole map baked small; click it to jump",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <minimap_scene>(); }}};
}
