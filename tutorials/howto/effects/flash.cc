//
// How-to > Effects, recipe 52: Flash the screen on a hit
//
// Space strikes the boss: the screen flashes white for an instant and turns red, a little
// redder for each hit, then calms down. The red is the world layer's tint, which multiplies its
// colours; the white is a layer of white light added over the world, faded by its opacity. The
// boss's energy bar, on a layer above both, keeps its colours.
//
// Controls: Space strikes the boss, Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <algorithm>
#include <initializer_list>
#include <memory>

namespace {
    using namespace effects;

    // The boss: a purple disc with two eyes, looking down at the stage.
    void draw_boss() {
        const neutrino::render_pos centre{480.0f, 170.0f};
        neutrino::draw_circle_fill(centre, 70.0f, neutrino::color{150, 70, 200});
        for (const float side : {-25.0f, 25.0f}) {
            const neutrino::render_pos eye{centre.x + side, centre.y - 18.0f};
            neutrino::draw_circle_fill(eye, 14.0f, neutrino::colors::white);
            neutrino::draw_circle_fill(neutrino::render_pos{eye.x + 2.0f, eye.y + 4.0f}, 6.0f,
                                       neutrino::color{40, 20, 60});
        }
    }

    class flash_scene final : public neutrino::base_scene {
        public:
            // Called by the game when the ball strikes the boss.
            void hit() {
                m_white = 1.0f;                              // a white flash at once...
                m_red = std::min(1.0f, m_red + 0.5f);        // ...and red that builds up
                m_energy = std::max(0, m_energy - 1);
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();   // back to the cards
                    return;
                }
                if (in.pressed(neutrino::key::space)) {
                    hit();                   // the demo: Space is the ball striking the boss
                }
                const float seconds = dt.count();
                m_white = std::max(0.0f, m_white - seconds / 0.15f);   // gone in 0.15 s
                m_red = std::max(0.0f, m_red - seconds / 2.0f);        // slower

                style_of(m_world).tint = neutrino::colors::white.mix(hurt_red, m_red);
                style_of(m_flash).opacity = 0.8f * m_white;
            }

            void render() override {
                WITH_LAYER(m_world) {
                    draw_stage();
                    draw_boss();
                }
                if (neutrino::needs_redraw(m_flash)) {
                    WITH_LAYER(m_flash) {
                        neutrino::draw_rect_fill(screen, neutrino::colors::white);   // drawn once
                    }
                }
                WITH_LAYER(m_hud) {
                    neutrino::draw_text(neutrino::point{16, 16}, "BOSS", m_font);
                    neutrino::draw_rect_fill(neutrino::rect{60, 16, 10 * max_energy + 4, 16}, neutrino::colors::black);
                    neutrino::draw_rect_fill(neutrino::rect{62, 18, 10 * m_energy, 12}, neutrino::colors::firebrick);
                }
            }

        private:
            static constexpr neutrino::color hurt_red{255, 80, 80};
            static constexpr int max_energy = 20;

            neutrino::layer_id m_world = declare_layer();
            neutrino::layer_id m_flash = declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                                        .style = {.blend = neutrino::blend_mode::add,
                                                                  .opacity = 0.0f}});
            neutrino::layer_id m_hud = declare_layer();
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_white = 0.0f;
            float m_red = 0.0f;
            int m_energy = max_energy;
    };

    const tutorials::registration card{{
        .part = 52,
        .title = "Flash the screen on a hit",
        .summary = "Space strikes the boss: a white flash, then red",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <flash_scene>(); }}};
}
