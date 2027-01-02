//
// How-to > Effects, recipe 53: Darken the level round a few lights
//
// The level goes dark round a torch that wanders over the stage and two lamps, then brightens
// back over the last second. The darkness is a layer combined with the mul blend: a dark fill
// with the lights added into it, soft pools that fall off to nothing. Its opacity lifts it.
// The word DARKNESS, on a layer above it, stays bright.
//
// Controls: Space brings the darkness back, Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>

namespace {
    using namespace effects;

    // Adds a pool of light round @p centre: @p c in the middle, nothing at @p radius.
    void draw_light(neutrino::render_pos centre, float radius, neutrino::color c) {
        constexpr int sides = 32;
        const neutrino::color rim{c.r, c.g, c.b, 0};   // add multiplies by alpha: nothing
        std::array <neutrino::vertex, 3 * sides> fan;
        for (std::size_t i = 0; i < sides; ++i) {
            const float a0 = 6.2831853f * static_cast <float>(i) / sides;
            const float a1 = 6.2831853f * static_cast <float>(i + 1) / sides;
            fan[3 * i] = {.position = centre, .color = c};
            fan[3 * i + 1] = {.position = {centre.x + radius * std::cos(a0), centre.y + radius * std::sin(a0)},
                              .color = rim};
            fan[3 * i + 2] = {.position = {centre.x + radius * std::cos(a1), centre.y + radius * std::sin(a1)},
                              .color = rim};
        }
        neutrino::draw_geometry(fan);
    }

    class darkness_scene final : public neutrino::base_scene {
        public:
            // Called by the game when the paddle catches the darkness capsule.
            void start_darkness() {
                m_dark_left = dark_time;
            }

            // The demo: the capsule is caught as the scene opens, and again at each Space.
            void on_enter() override {
                start_darkness();
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();   // back to the cards
                    return;
                }
                if (in.pressed(neutrino::key::space)) {
                    start_darkness();        // the demo
                }
                const float seconds = dt.count();
                m_time += seconds;
                m_dark_left = std::max(0.0f, m_dark_left - seconds);
                // Full darkness until the last second, then it brightens back.
                style_of(m_dark).opacity = std::min(1.0f, m_dark_left / 1.0f);
            }

            void render() override {
                WITH_LAYER(m_world) {
                    draw_stage();
                }
                WITH_LAYER(m_dark) {
                    neutrino::draw_rect_fill(screen, neutrino::color{25, 25, 55});   // the dark
                    WITH_STATE() {
                        neutrino::set_draw_blend_mode(neutrino::blend_mode::add);   // lights add up
                        const float flicker = 1.0f + 0.06f * std::sin(31.0f * m_time);
                        draw_light(torch(), 140.0f * flicker, neutrino::color{255, 210, 150});
                        draw_light(neutrino::render_pos{100.0f, 200.0f}, 90.0f, neutrino::color{120, 180, 255});
                        draw_light(neutrino::render_pos{560.0f, 200.0f}, 90.0f, neutrino::color{120, 255, 160});
                    }
                }
                WITH_LAYER(m_hud) {
                    neutrino::draw_text(neutrino::point{16, 16}, "DARKNESS", m_font, {.color = neutrino::colors::gold});
                }
            }

        private:
            static constexpr float dark_time = 4.0f;   // seconds

            // The torch the player carries, wandering over the stage.
            [[nodiscard]] neutrino::render_pos torch() const {
                return {320.0f + 180.0f * std::sin(0.7f * m_time), 230.0f + 30.0f * std::sin(1.3f * m_time)};
            }

            neutrino::layer_id m_world = declare_layer();
            neutrino::layer_id m_dark = declare_layer({.style = {.blend = neutrino::blend_mode::mul}});
            neutrino::layer_id m_hud = declare_layer();
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_time = 0.0f;
            float m_dark_left = 0.0f;
    };

    const tutorials::registration card{{
        .part = 53,
        .title = "Darken the level round lights",
        .summary = "A torch and two lamps in the dark; Space: again",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <darkness_scene>(); }}};
}
