//
// Neutrino How-to Recipe 32: Scroll and Zoom the Map
//
// The map of recipe 31, moved by the player: a drag with the left button keeps the world point
// under the mouse under it, the arrow keys move the view as fast on screen at every zoom, and
// the wheel zooms about the cursor, so the place under it stays where it is. The view stays on
// the map. A label shows the zoom.
//
// Controls: drag with the left button, the arrow keys scroll, the wheel zooms, Escape goes
// back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <map.hh>
#include <tutorials.hh>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace {
    class map_scroll_scene : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                const neutrino::render_pos mouse = in.pointer().render;

                // Arrow keys: the same speed on screen at every zoom.
                const float step = 400.0f * dt.count() / m_cam.zoom;
                if (in.held(neutrino::key::left)) {
                    m_cam.target.x -= step;
                }
                if (in.held(neutrino::key::right)) {
                    m_cam.target.x += step;
                }
                if (in.held(neutrino::key::up)) {
                    m_cam.target.y -= step;
                }
                if (in.held(neutrino::key::down)) {
                    m_cam.target.y += step;
                }

                // Dragging: the world point under the mouse stays under it.
                if (in.held(neutrino::mouse_button::left)) {
                    m_cam.target += neutrino::to_world_coords(m_last_mouse, m_cam) -
                                    neutrino::to_world_coords(mouse, m_cam);
                }
                m_last_mouse = mouse;

                // The wheel zooms about the cursor: the world point under it before the zoom is
                // under it after.
                if (in.wheel() != 0) {
                    const neutrino::world_pos before = neutrino::to_world_coords(mouse, m_cam);
                    m_cam.zoom = std::clamp(m_cam.zoom * std::pow(1.25f, static_cast <float>(in.wheel())), 0.5f, 4.0f);
                    m_cam.target += before - neutrino::to_world_coords(mouse, m_cam);
                }

                keep_view_on_map();
            }

            void render() override {
                draw_map(m_map, m_terrain, m_cam);

                char zoom[32];
                std::snprintf(zoom, sizeof zoom, "zoom %.2f", static_cast <double>(m_cam.zoom));
                neutrino::draw_rect_fill(neutrino::rect{8, 8, 92, 20}, neutrino::color{0, 0, 0, 170});
                neutrino::draw_text(neutrino::point{14, 14}, zoom, m_font);
            }

        private:
            // The view stays on the map; a view larger than the map is centred on it.
            void keep_view_on_map() {
                const neutrino::dim size = neutrino::render_size();
                const float half_width = static_cast <float>(size.width) / 2.0f / m_cam.zoom;
                const float half_height = static_cast <float>(size.height) / 2.0f / m_cam.zoom;
                const auto keep = [](float target, float half_view, float extent) {
                    return extent > 2.0f * half_view ? std::clamp(target, half_view, extent - half_view)
                                                     : extent / 2.0f;
                };
                m_cam.target.x = keep(m_cam.target.x, half_width, m_map.width());
                m_cam.target.y = keep(m_cam.target.y, half_height, m_map.height());
            }

            tile_map m_map = make_map(96, 64);
            neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                                neutrino::atlas_texture_format::rgba,
                                                                neutrino::texture_filter::nearest, terrain_pictures);
            neutrino::camera m_cam{.target = {1100.0f, 300.0f}, .zoom = 1.0f};
            neutrino::render_pos m_last_mouse{};
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    };

    const tutorials::registration card{{
        .part = 32,
        .title = "Scroll and zoom the map",
        .summary = "Drag, arrow keys, wheel zoom about the cursor",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <map_scroll_scene>();
        }}};
}
