//
// How-to > Screens and transitions, recipe 61: Show a pause screen over the frozen game
//
// A ball bounces over the stage. P pushes a pause screen over the game: the game stands still
// where it is, dimmed by a veil that fades in, under PAUSED. P again goes on.
//
// Controls: P pauses and goes on; Escape in the pause goes on too, and in the game goes back to
// the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <algorithm>
#include <memory>

namespace {
    using namespace stage;

    class pause_scene final : public neutrino::base_scene {
        public:
            // The game below shows, but stops.
            [[nodiscard]] neutrino::scene_flags flags() const override {
                return neutrino::scene_flags::pauses_below;
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                // This scene's own update runs: the veil fades in over 0.2 s.
                float& opacity = style_of(m_veil).opacity;
                opacity = std::min(1.0f, opacity + dt.count() / 0.2f);
                if (in.pressed(neutrino::key::p) || in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                }
            }

            void render() override {
                if (neutrino::needs_redraw(m_veil)) {
                    WITH_LAYER(m_veil) {
                        neutrino::draw_rect_fill(screen, neutrino::color{0, 0, 0, 160});   // dims the game
                        neutrino::draw_text(neutrino::point{screen_w / 2, 130}, "PAUSED", m_font,
                                            {.align = neutrino::text_align::center, .scale = 3.0f});
                        neutrino::draw_text(neutrino::point{screen_w / 2, 200}, "P TO GO ON", m_font,
                                            {.color = neutrino::colors::light_gray,
                                             .align = neutrino::text_align::center});
                    }
                }
            }

        private:
            neutrino::layer_id m_veil = declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                                       .style = {.opacity = 0.0f}});
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
    };

    // The game: a ball bouncing over the stage. It draws only from m_time, which only its
    // fixed_update() moves on, so while the pause stops its fixed_update() it stands still.
    class game_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
                if (in.pressed(neutrino::key::p)) {
                    neutrino::push_scene(std::make_unique <pause_scene>());
                }
            }

            void render() override {
                draw_game(m_time, m_font);
            }

        private:
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 61,
        .title = "A pause screen over the game",
        .summary = "P freezes the game under a veil that fades in",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <game_scene>(); }}};
}
