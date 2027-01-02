//
// How-to > Screens and transitions, recipe 63: Fade the level in from white and out to black
//
// The level fades in from white when it starts. D stands for the player losing a life: the
// screen fades to black, and the level starts again, fading in from white. The ball rolls on
// under both fades. One white cover layer, drawn once, does both: its tint picks the colour and
// its opacity is the fade.
//
// Controls: D loses a life; Escape goes back to the cards.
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
    using namespace stage;

    class level_scene final : public neutrino::base_scene {
        public:
            void on_enter() override {
                start_fade(neutrino::colors::white, 1.0f, 0.0f, 0.6f);   // the level appears
            }

            // Called when the player loses a life: here, on D.
            void die() {
                start_fade(neutrino::colors::black, 0.0f, 1.0f, 0.8f);
                m_dying = true;
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                if (in.pressed(neutrino::key::d) && !m_dying) {
                    die();
                }
                const float seconds = dt.count();
                m_time += seconds;
                m_fade_t = std::min(1.0f, m_fade_t + seconds / m_fade_time);
                style_of(m_cover).opacity = std::lerp(m_fade_from, m_fade_to, m_fade_t);
                if (m_dying && m_fade_t >= 1.0f) {        // black: start the level again
                    m_dying = false;
                    m_time = 0.0f;                        // here, the whole level
                    start_fade(neutrino::colors::white, 1.0f, 0.0f, 0.6f);
                }
            }

            void render() override {
                WITH_LAYER(m_world) {
                    draw_stage(40.0f + std::fmod(160.0f * m_time, 560.0f), 240.0f);
                }
                WITH_LAYER(m_hud) {
                    neutrino::draw_text(neutrino::point{16, 16}, "LIVES 3", m_font);
                }
                if (neutrino::needs_redraw(m_cover)) {
                    WITH_LAYER(m_cover) {
                        neutrino::draw_rect_fill(screen, neutrino::colors::white);   // tinted when shown
                    }
                }
            }

        private:
            // The cover goes from `from` to `to` opacity in `seconds`, in colour `c`.
            void start_fade(neutrino::color c, float from, float to, float seconds) {
                style_of(m_cover).tint = c;
                m_fade_from = from;
                m_fade_to = to;
                m_fade_time = seconds;
                m_fade_t = 0.0f;
            }

            neutrino::layer_id m_world = declare_layer();
            neutrino::layer_id m_hud = declare_layer();
            neutrino::layer_id m_cover = declare_layer({.redraw = neutrino::redraw_mode::on_demand});
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_time = 0.0f;
            float m_fade_from = 0.0f;
            float m_fade_to = 0.0f;
            float m_fade_time = 1.0f;
            float m_fade_t = 1.0f;
            bool m_dying = false;
    };

    const tutorials::registration card{{
        .part = 63,
        .title = "Fades from white and to black",
        .summary = "A cover layer's tint and opacity; D loses a life",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <level_scene>(); }}};
}
