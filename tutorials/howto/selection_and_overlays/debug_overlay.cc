//
// Neutrino How-to Recipe 47: Toggle a debug overlay
//
// Five balls bounce round the screen. F3 turns on an overlay of what the code sees: each ball's
// hitbox, its velocity as an arrow a quarter of a second long, its centre, a dashed grid every
// 40 units and a count of the bodies. The overlay is a layer declared last, so it is over
// everything; while it is off the layer is not pushed, and costs nothing.
//
// Controls: F3 shows or hides the overlay, Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include <memory>
#include <string>
#include <vector>

namespace {
    class debug_overlay_scene : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                if (in.pressed(neutrino::key::f3)) {
                    m_debug = !m_debug;
                }
                for (ball& b : m_balls) {
                    b.at += b.velocity * dt.count();
                    // Bounce off the edges: turn back only when moving out.
                    if ((b.at.x < b.radius && b.velocity.x < 0) || (b.at.x > 640.0f - b.radius && b.velocity.x > 0)) {
                        b.velocity.x = -b.velocity.x;
                    }
                    if ((b.at.y < b.radius && b.velocity.y < 0) || (b.at.y > 360.0f - b.radius && b.velocity.y > 0)) {
                        b.velocity.y = -b.velocity.y;
                    }
                }
            }

            void render() override {
                WITH_LAYER(m_world) {
                    neutrino::draw_rect_fill(neutrino::rect{0, 0, 640, 360}, neutrino::color{24, 28, 40, 255});
                    for (const ball& b : m_balls) {
                        neutrino::draw_circle_fill(b.at, b.radius, b.colour);
                    }
                }
                if (m_debug) {
                    WITH_LAYER(m_overlay) {
                        draw_debug();
                    }
                }
            }

        private:
            struct ball {
                neutrino::render_pos at;
                neutrino::render_delta velocity;   // render units a second
                float radius;
                neutrino::color colour;
            };

            void draw_debug() const {
                WITH_STATE() {
                    // A grid of dashed lines every 40 units.
                    neutrino::set_line_style(neutrino::line_style::dashed(2.0f, 4.0f));
                    const neutrino::color faint{255, 255, 255, 40};
                    for (int x = 0; x < 640; x += 40) {
                        neutrino::draw_line(neutrino::point{x, 0}, neutrino::point{x, 359}, faint);
                    }
                    for (int y = 0; y < 360; y += 40) {
                        neutrino::draw_line(neutrino::point{0, y}, neutrino::point{639, y}, faint);
                    }
                    neutrino::set_line_style(neutrino::line_style::solid());

                    for (const ball& b : m_balls) {
                        // The hitbox, the velocity (a quarter of a second ahead) and the centre.
                        const float r = b.radius;
                        const neutrino::render_rect hitbox{b.at.x - r, b.at.y - r, 2 * r, 2 * r};
                        neutrino::draw_rect(hitbox, neutrino::colors::lime_green);
                        const neutrino::render_pos ahead = b.at + b.velocity * 0.25f;
                        neutrino::draw_arrow(b.at, ahead, 6.0f, 30.0f, 1.0f, neutrino::colors::orange);
                        neutrino::draw_cross(b.at, 3.0f, 1.0f, neutrino::colors::white);
                    }
                }
                const std::string count = "F3 debug: " + std::to_string(m_balls.size()) + " bodies";
                neutrino::draw_text(neutrino::point{8, 8}, count, m_font, {.color = neutrino::colors::lime_green});
            }

            neutrino::layer_id m_world = declare_layer();
            neutrino::layer_id m_overlay = declare_layer();   // declared last: over everything
            bool m_debug = false;
            std::vector <ball> m_balls{
                {{100, 80}, {90, 60}, 14, {230, 90, 70, 255}},   {{300, 200}, {-120, 40}, 20, {90, 170, 230, 255}},
                {{500, 120}, {60, -110}, 10, {240, 210, 80, 255}}, {{420, 280}, {-70, -80}, 16, {120, 210, 120, 255}},
                {{180, 260}, {140, -30}, 12, {200, 120, 220, 255}},
            };
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    };

    const tutorials::registration card{{
        .part = 47,
        .title = "Toggle a debug overlay",
        .summary = "Hitboxes, velocity arrows and a grid on F3",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <debug_overlay_scene>();
        }}};
}
