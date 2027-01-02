//
// Neutrino How-to Recipe 44: Drag a selection rectangle
//
// Twelve units on the map. Pressing the left button starts a box, dragging stretches it, and
// releasing selects the units inside; while the drag lasts, the units the box would select are
// ringed. The box's first corner is kept in world coordinates, so the arrow keys can scroll the
// map in the middle of a drag and the box stays on what it was started on.
//
// Controls: drag with the left button to select, the arrow keys scroll, Escape goes back to the
// cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>

#include <map.hh>
#include <tutorials.hh>

#include <algorithm>
#include <memory>
#include <optional>
#include <vector>

namespace {
    class drag_select_scene : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                const neutrino::pointer_state& pointer = in.pointer();

                // The arrow keys scroll, also in the middle of a drag.
                const float step = 300.0f * dt.count() / m_cam.zoom;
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

                // The pointer counts only while it is on the screen: a scene covered by an overlay
                // gets none, and no release either, so a drag whose button is up is over.
                if (pointer.on_screen) {
                    m_mouse = pointer.render;
                }
                if (in.pressed(neutrino::mouse_button::left) && pointer.on_screen) {
                    m_anchor = neutrino::to_world_coords(m_mouse, m_cam);   // in the world: it scrolls with the map
                }
                if (m_anchor && !in.held(neutrino::mouse_button::left) && !in.released(neutrino::mouse_button::left)) {
                    m_anchor.reset();
                }
                if (in.released(neutrino::mouse_button::left) && m_anchor) {
                    const neutrino::world_bounds box = drag_box();
                    for (unit& u : m_units) {
                        u.selected = box.contains(u.at);
                    }
                    m_anchor.reset();
                }
            }

            void render() override {
                draw_map(m_map, m_terrain, m_cam);
                const std::optional <neutrino::world_bounds> box =
                    m_anchor ? std::optional <neutrino::world_bounds>(drag_box()) : std::nullopt;
                for (const unit& u : m_units) {
                    const bool marked = box ? box->contains(u.at) : u.selected;
                    if (marked) {
                        neutrino::draw_circle(u.at, 10.0f, neutrino::colors::yellow);
                    }
                    neutrino::draw_circle_fill(u.at, 6.0f, neutrino::colors::black);
                    neutrino::draw_circle_fill(u.at, 5.0f, neutrino::color{70, 120, 240, 255});
                }
                if (box) {
                    neutrino::draw_rect_fill(*box, neutrino::color{90, 170, 255, 50});
                    neutrino::draw_rect(*box, neutrino::color{150, 200, 255, 255});
                }
            }

        private:
            struct unit {
                neutrino::world_pos at;
                bool selected = false;
            };

            // The box from the anchor to the mouse, in the world, whichever way it was dragged.
            [[nodiscard]] neutrino::world_bounds drag_box() const {
                const neutrino::world_pos a = *m_anchor;
                const neutrino::world_pos b = neutrino::to_world_coords(m_mouse, m_cam);
                return {{std::min(a.x, b.x), std::min(a.y, b.y)}, {std::max(a.x, b.x), std::max(a.y, b.y)}};
            }

            tile_map m_map = make_map(96, 64);
            neutrino::atlas m_terrain =
                neutrino::atlas::create(terrain_pictures(), neutrino::atlas_texture_format::rgba,
                                        neutrino::texture_filter::nearest, terrain_pictures);
            neutrino::camera m_cam{.target = {800.0f, 330.0f}, .zoom = 1.0f};
            std::vector <unit> m_units{{{580, 340}}, {{650, 370}}, {{720, 330}}, {{790, 380}}, {{860, 350}},
                                       {{600, 430}}, {{680, 450}}, {{770, 440}}, {{850, 460}}, {{680, 250}},
                                       {{1000, 380}}, {{1070, 470}}};
            std::optional <neutrino::world_pos> m_anchor;
            neutrino::render_pos m_mouse{};
    };

    const tutorials::registration card{{
        .part = 44,
        .title = "Drag a selection rectangle",
        .summary = "A box from press to release selects the units",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <drag_select_scene>();
        }}};
}
