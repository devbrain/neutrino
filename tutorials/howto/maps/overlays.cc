//
// Neutrino How-to Recipe 35: Switch Map Overlays On and Off
//
// The map of recipe 31 as a stack of five overlays, each on a layer of its own: the terrain,
// three cities, the fog of war, the units' ranges and the units. Keys 1 to 5 switch them, and
// each fades in or out over a sixth of a second. The layers are stacked in the order they are
// declared, whatever order render() draws them in, and a legend on a sixth layer, declared
// last, is always on top.
//
// Controls: 1 terrain, 2 cities, 3 fog, 4 ranges, 5 units, Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>
#include <neutrino/video/texture.hh>

#include <map.hh>
#include <tutorials.hh>

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
    struct city {
        int col, row;
        neutrino::color owner;
    };

    struct unit {
        neutrino::world_pos at;
        float range;    // world pixels
    };

    class overlays_scene : public neutrino::base_scene {
        public:
            enum overlay : std::size_t {
                terrain_layer, cities_layer, fog_layer, ranges_layer, units_layer, overlay_count
            };

            void on_enter() override {
                // The fog, one texel per tile. The units stand still, so it is written once.
                m_fog = neutrino::texture::create(neutrino::dim{m_map.cols, m_map.rows},
                                                  neutrino::texture_access::streaming);
                if (m_fog) {
                    upload_fog(*m_fog);
                    m_fog->on_lost([this](neutrino::texture& t) { upload_fog(t); });
                }
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                // Keys 1 to 5 switch the overlays; each fades in or out in a sixth of a second.
                for (std::size_t i = 0; i < overlay_count; ++i) {
                    if (in.pressed(toggle_keys[i])) {
                        m_shown.flip(i);
                    }
                    float& opacity = style_of(m_layer[i]).opacity;
                    const float goal = m_shown[i] ? 1.0f : 0.0f;
                    opacity += std::clamp(goal - opacity, -6.0f * dt.count(), 6.0f * dt.count());
                }
            }

            void render() override {
                // The camera first: the cities, ranges and units are drawn at world positions
                // whether the terrain is shown or not.
                neutrino::set_camera(m_cam);
                // A layer at opacity 0 is not drawn into at all; an every-frame layer not pushed
                // shows nothing.
                const auto on = [this](overlay o) { return style_of(m_layer[o]).opacity > 0.0f; };
                if (on(terrain_layer)) {
                    WITH_LAYER(m_layer[terrain_layer]) {
                        draw_map(m_map, m_terrain, m_cam);
                    }
                }
                if (on(cities_layer)) {
                    WITH_LAYER(m_layer[cities_layer]) {
                        draw_cities();
                    }
                }
                if (on(fog_layer)) {
                    WITH_LAYER(m_layer[fog_layer]) {
                        draw_fog();
                    }
                }
                if (on(ranges_layer)) {
                    WITH_LAYER(m_layer[ranges_layer]) {
                        draw_ranges();
                    }
                }
                if (on(units_layer)) {
                    WITH_LAYER(m_layer[units_layer]) {
                        draw_units();
                    }
                }
                WITH_LAYER(m_legend) {
                    draw_legend();
                }
            }

        private:
            static constexpr std::array <neutrino::key, overlay_count> toggle_keys{
                neutrino::key::num_1, neutrino::key::num_2, neutrino::key::num_3, neutrino::key::num_4,
                neutrino::key::num_5};
            static constexpr std::array <std::string_view, overlay_count> names{
                "terrain", "cities", "fog", "ranges", "units"};

            // Each city two tiles square, as a block 4 world pixels inside its tiles.
            void draw_cities() const {
                for (const city& c : m_cities) {
                    const float x = static_cast <float>(c.col * tile);
                    const float y = static_cast <float>(c.row * tile);
                    const neutrino::world_bounds block{{x + 4.0f, y + 4.0f},
                                                       {x + 2.0f * tile - 4.0f, y + 2.0f * tile - 4.0f}};
                    neutrino::draw_rect_fill(block, c.owner);
                    neutrino::draw_rect(block, neutrino::colors::black);
                }
            }

            // The fog is in map space: the camera places its texture on the map's rectangle.
            void draw_fog() const {
                if (m_fog) {
                    const neutrino::render_pos origin =
                        neutrino::to_render_coords(neutrino::world_pos{0.0f, 0.0f}, m_cam);
                    neutrino::draw_texture(*m_fog, neutrino::render_rect{origin.x, origin.y, m_map.width() * m_cam.zoom,
                                                                         m_map.height() * m_cam.zoom});
                }
            }

            // Each unit's range: a faint disc and its rim, a radius in world pixels about the unit.
            void draw_ranges() const {
                for (const unit& u : m_units) {
                    neutrino::draw_circle_fill(u.at, u.range, neutrino::color{255, 140, 0, 40});
                    neutrino::draw_circle(u.at, u.range, neutrino::color{255, 90, 0, 255});
                }
            }

            // Each unit a white square, 10 world pixels wide, with a black edge.
            void draw_units() const {
                for (const unit& u : m_units) {
                    const neutrino::world_bounds marker{{u.at.x - 5.0f, u.at.y - 5.0f},
                                                        {u.at.x + 5.0f, u.at.y + 5.0f}};
                    neutrino::draw_rect_fill(marker, neutrino::colors::white);
                    neutrino::draw_rect(marker, neutrino::colors::black);
                }
            }

            // The five overlays and their keys, white when asked for and grey when not.
            void draw_legend() const {
                const neutrino::color grey{110, 110, 110, 255};
                neutrino::draw_rect_fill(neutrino::rect{8, 8, 92, 60}, neutrino::color{0, 0, 0, 170});
                for (std::size_t i = 0; i < overlay_count; ++i) {
                    const std::string line = std::to_string(i + 1) + " " + std::string(names[i]);
                    const neutrino::color colour = m_shown[i] ? neutrino::colors::white : grey;
                    neutrino::draw_text(neutrino::point{14, 14 + 10 * static_cast <int>(i)}, line, m_font,
                                        {.color = colour});
                }
            }

            // Clear within 5 tiles of a unit, dimmed within 10 (the land they crossed to get
            // here), black elsewhere.
            void upload_fog(neutrino::texture& t) const {
                std::vector <std::uint32_t> pixels(m_map.cells.size());
                for (int r = 0; r < m_map.rows; ++r) {
                    for (int c = 0; c < m_map.cols; ++c) {
                        float nearest = 1e9f;   // tiles from the tile's centre to the nearest unit
                        for (const unit& u : m_units) {
                            const float dx = (static_cast <float>(c) + 0.5f) * tile - u.at.x;
                            const float dy = (static_cast <float>(r) + 0.5f) * tile - u.at.y;
                            nearest = std::min(nearest, std::hypot(dx, dy) / tile);
                        }
                        const std::uint8_t alpha = nearest <= 5.0f ? 0 : nearest <= 10.0f ? 150 : 255;
                        pixels[static_cast <std::size_t>(r * m_map.cols + c)] =
                            neutrino::to_rgba32(neutrino::color{0, 0, 0, alpha});
                    }
                }
                t.update(pixels);
            }

            std::array <neutrino::layer_id, overlay_count> m_layer{declare_layer(), declare_layer(), declare_layer(),
                                                                   declare_layer(), declare_layer()};
            neutrino::layer_id m_legend = declare_layer();
            std::bitset <overlay_count> m_shown{0b11111};

            tile_map m_map = make_map(96, 64);
            neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                                neutrino::atlas_texture_format::rgba,
                                                                neutrino::texture_filter::nearest, terrain_pictures);
            std::vector <city> m_cities{{42, 16, {220, 50, 40, 255}}, {62, 9, {60, 110, 230, 255}},
                                        {33, 23, {240, 200, 40, 255}}};
            std::vector <unit> m_units{{{620.0f, 230.0f}, 80.0f}, {{820.0f, 330.0f}, 96.0f},
                                       {{1020.0f, 170.0f}, 72.0f}};
            std::optional <neutrino::texture> m_fog;
            neutrino::camera m_cam{.target = {800.0f, 240.0f}};
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    };

    const tutorials::registration card{{
        .part = 35,
        .title = "Switch map overlays on and off",
        .summary = "Keys 1 to 5 fade five map layers in and out",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <overlays_scene>(); }}};
}
