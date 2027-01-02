//
// How-to > HUD and text, recipe 16: Blink a message and count up a bonus
//
// A status bar where GET READY blinks ten times in three seconds, then goes; below it a LEVEL
// COMPLETE panel where the time left turns into score at a steady rate: thirty seconds of it a
// second, 50 points each. Under ten seconds the time turns red. Both are timers kept in
// fixed_update(). A timer stands in for the game: six seconds after they start, both start
// again.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include "screen.hh"

#include <cmath>
#include <memory>
#include <string>

namespace {
    using namespace hud_and_text;

    class blink_and_count_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_ready_time += dt.count();
                if (m_time_left > 0) {
                    // Remaining time becomes score at a fixed rate, whatever the frame rate.
                    m_bonus_clock += dt.count();
                    while (m_bonus_clock >= bonus_step && m_time_left > 0) {
                        m_bonus_clock -= bonus_step;
                        --m_time_left;
                        m_score += points_per_second;
                    }
                }
                // The demo: six seconds in, the message and the count start again.
                if (m_ready_time >= 6.0f) {
                    start();
                }
            }

            void render() override {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{34, 40, 70});

                // A status bar: GET READY blinks 10 times in 3 seconds, then goes.
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, 40}, neutrino::colors::black);
                if (m_ready_time < 3.0f && std::fmod(m_ready_time, 0.3f) < 0.15f) {
                    neutrino::draw_text(neutrino::point{screen_w / 2, 4}, "GET READY", m_font,
                                        {.color = neutrino::color{255, 220, 60}, .align = neutrino::text_align::center,
                                         .scale = 2.0f});
                }

                // A panel: the time left turns into score.
                const neutrino::rect panel{170, 110, 300, 150};
                neutrino::draw_rect_fill(panel, neutrino::color{0, 0, 0, 180});
                neutrino::draw_rect(panel, neutrino::color{200, 200, 220});
                neutrino::draw_text(neutrino::point{320, 126}, "LEVEL COMPLETE", m_font,
                                    {.color = neutrino::color{250, 214, 140}, .align = neutrino::text_align::center,
                                     .scale = 2.0f});
                const neutrino::color time_colour = m_time_left < 10 ? neutrino::color{240, 70, 70}
                                                                     : neutrino::colors::white;
                neutrino::draw_text(neutrino::point{200, 180}, "TIME", m_font, {.scale = 2.0f});
                neutrino::draw_text(neutrino::point{440, 180}, std::to_string(m_time_left), m_font,
                                    {.color = time_colour, .align = neutrino::text_align::right, .scale = 2.0f});
                neutrino::draw_text(neutrino::point{200, 216}, "SCORE", m_font, {.scale = 2.0f});
                neutrino::draw_text(neutrino::point{440, 216}, std::to_string(m_score), m_font,
                                    {.align = neutrino::text_align::right, .scale = 2.0f});
            }

        private:
            static constexpr float bonus_step = 1.0f / 30.0f;   // 30 seconds of time a second
            static constexpr int points_per_second = 50;
            static constexpr int level_time = 87;      // seconds left when the level ends
            static constexpr int level_score = 12400;  // the score then

            // GET READY from the start, and the count from the level's end.
            void start() {
                m_ready_time = 0.0f;
                m_time_left = level_time;
                m_score = level_score;
                m_bonus_clock = 0.0f;
            }

            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_ready_time = 0.0f;
            int m_time_left = level_time;
            int m_score = level_score;
            float m_bonus_clock = 0.0f;
    };

    const tutorials::registration card{{
        .part = 16,
        .title = "Blink text, count up a bonus",
        .summary = "GET READY blinks; the time left turns into score",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <blink_and_count_scene>();
        }}};
}
