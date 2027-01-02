//
// How-to > Effects, recipe 51: Shake the world, not the HUD
//
// Space hits the stage: its layer jolts and settles, while the trauma bar on the HUD's layer
// above it stays still. A hit adds trauma, which drains at a steady rate; the world layer's
// offset is the trauma squared times smooth noise, so nothing is drawn differently.
//
// Controls: Space hits, Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <algorithm>
#include <cmath>
#include <memory>

namespace {
    using namespace effects;

    class shake_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();   // back to the cards
                    return;
                }
                const float seconds = dt.count();
                m_time += seconds;
                if (in.pressed(neutrino::key::space)) {
                    hit(0.5f);               // the demo: Space is a hit
                }
                m_trauma = std::max(0.0f, m_trauma - 0.8f * seconds);   // calms down
                const float shake = m_trauma * m_trauma;                // a small hit barely moves
                style_of(m_world).offset = neutrino::render_delta{max_offset * shake * noise(m_time, 0.0f),
                                                                  max_offset * shake * noise(m_time, 3.7f)};
            }

            void render() override {
                // The base layer does not move: where the shaken world uncovers it, it shows
                // the world's own sky colour instead of black.
                neutrino::draw_rect_fill(screen, sky);
                WITH_LAYER(m_world) {
                    draw_stage();
                }
                WITH_LAYER(m_hud) {
                    neutrino::draw_rect_fill(neutrino::rect{16, 16, 204, 20}, neutrino::color{0, 0, 0, 160});
                    neutrino::draw_rect_fill(neutrino::rect{18, 18, static_cast <int>(200 * m_trauma), 16},
                                             neutrino::colors::orange_red);
                    neutrino::draw_text(neutrino::point{230, 18}, "TRAUMA", m_font);
                }
            }

            // A hit of 0.5 shakes hard; small ones add up.
            void hit(float amount) {
                m_trauma = std::min(1.0f, m_trauma + amount);
            }

        private:
            static constexpr float max_offset = 12.0f;   // render units, at trauma 1

            // Smooth noise in -1..1: two sines at unrelated rates; the pattern repeats every 2π s.
            [[nodiscard]] static float noise(float t, float seed) {
                return 0.6f * std::sin(43.0f * t + seed) + 0.4f * std::sin(67.0f * t + 2.0f * seed);
            }

            neutrino::layer_id m_world = declare_layer();
            neutrino::layer_id m_hud = declare_layer();
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_trauma = 0.0f;
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 51,
        .title = "Shake the world, not the HUD",
        .summary = "Space hits: the stage jolts, the HUD stays still",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <shake_scene>(); }}};
}
