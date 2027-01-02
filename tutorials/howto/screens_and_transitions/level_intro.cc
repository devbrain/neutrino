//
// How-to > Screens and transitions, recipe 65: Slide a level title in letter by letter
//
// "LEVEL 12" slides in over the stage one letter after another, each from the right edge to its
// place, fast and then gently. The title holds, then fades out.
//
// Controls: R slides the title in again; Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string_view>

namespace {
    using namespace stage;

    class intro_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                if (in.pressed(neutrino::key::r)) {
                    m_intro = 0.0f;                      // the title slides in again
                }
                m_intro += dt.count();
                // Hold the title, then fade it out.
                style_of(m_title).opacity = std::clamp((fade_at + 0.4f - m_intro) / 0.4f, 0.0f, 1.0f);
            }

            void render() override {
                WITH_LAYER(m_world) {
                    draw_stage(320.0f, 260.0f);
                }
                if (m_intro < fade_at + 0.4f) {
                    WITH_LAYER(m_title) {
                        draw_title("LEVEL 12");
                    }
                }
            }

        private:
            static constexpr float delay = 0.08f;    // between two letters
            static constexpr float slide = 0.5f;     // one letter's slide
            static constexpr float fade_at = 2.0f;   // when the title starts to go

            void draw_title(std::string_view title) {
                const neutrino::text_params look{.color = neutrino::colors::gold, .scale = 4.0f};
                const int left = (screen_w - neutrino::measure(title, m_font, look).width) / 2;
                for (std::size_t i = 0; i < title.size(); ++i) {
                    // Where the letter ends: after the letters before it.
                    const int end_x = left + neutrino::offset_of(title, m_font, i, look).x;
                    const float t = std::clamp((m_intro - delay * static_cast <float>(i)) / slide, 0.0f, 1.0f);
                    const float eased = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);   // fast, then gentle
                    const float x = std::lerp(static_cast <float>(screen_w), static_cast <float>(end_x), eased);
                    neutrino::draw_text(neutrino::point{static_cast <int>(std::lround(x)), 120}, title.substr(i, 1),
                                        m_font, look);
                }
            }

            neutrino::layer_id m_world = declare_layer();
            neutrino::layer_id m_title = declare_layer();
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_intro = 0.0f;
    };

    const tutorials::registration card{{
        .part = 65,
        .title = "Level title, letter by letter",
        .summary = "LEVEL 12 slides in; R slides it in again",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <intro_scene>(); }}};
}
