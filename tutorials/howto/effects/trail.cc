//
// How-to > Effects, recipe 54: Leave a fading trail
//
// A ball bounces over a dark grid and leaves a glowing orange tail. The tail is drawn into an
// on-demand layer, which keeps its picture between frames: each frame adds the way the ball
// went since the last one, and now and then a translucent black fill fades what is there. The
// layer is combined with the add blend, so its faded black adds nothing to the grid below.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <cstdint>
#include <memory>

namespace {
    using namespace effects;

    // The background: a dark grid, a line every 32 units.
    void draw_grid() {
        neutrino::draw_rect_fill(screen, neutrino::color{22, 26, 44});
        const neutrino::color line{40, 46, 80};
        for (int x = 0; x < screen_w; x += 32) {
            neutrino::draw_line(neutrino::point{x, 0}, neutrino::point{x, screen_h - 1}, line);
        }
        for (int y = 0; y < screen_h; y += 32) {
            neutrino::draw_line(neutrino::point{0, y}, neutrino::point{screen_w - 1, y}, line);
        }
    }

    class trail_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();   // back to the cards
                    return;
                }
                const float seconds = dt.count();
                m_time += seconds;
                m_ball.x += m_vx * seconds;
                m_ball.y += m_vy * seconds;
                m_vy += 400.0f * seconds;                                   // gravity
                if (m_ball.y > screen_h - ball_radius && m_vy > 0.0f) {
                    m_vy = -480.0f;                                         // up again, as high
                }
                if ((m_ball.x < ball_radius && m_vx < 0.0f) || (m_ball.x > screen_w - ball_radius && m_vx > 0.0f)) {
                    m_vx = -m_vx;
                }
            }

            void render() override {
                if (neutrino::needs_redraw(m_back)) {
                    WITH_LAYER(m_back) {
                        draw_grid();
                    }
                }
                WITH_LAYER(m_trail) {
                    if (neutrino::needs_redraw(m_trail)) {
                        neutrino::clear();                  // nothing kept: start again
                        m_drawn_to = m_ball;
                        m_faded_at = m_time;
                    } else {
                        // Fade what is there: one big step per fade_every of simulated time, however
                        // many frames that took, as 8-bit colour would stop small steps short of black.
                        for (; m_time - m_faded_at >= fade_every; m_faded_at += fade_every) {
                            neutrino::draw_rect_fill(screen, neutrino::color{0, 0, 0, fade_alpha});
                        }
                    }
                    // The way the ball went since the last frame: no gaps at any frame rate.
                    neutrino::draw_line(m_drawn_to, m_ball, m_stroke);
                    m_drawn_to = m_ball;
                }
                WITH_LAYER(m_front) {
                    neutrino::draw_circle_fill(m_ball, ball_radius, neutrino::colors::light_yellow);
                }
            }

        private:
            static constexpr float ball_radius = 7.0f;
            static constexpr float fade_every = 0.05f;       // seconds
            static constexpr std::uint8_t fade_alpha = 50;   // takes away a fifth

            neutrino::layer_id m_back = declare_layer({.redraw = neutrino::redraw_mode::on_demand});
            neutrino::layer_id m_trail = declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                                        .style = {.blend = neutrino::blend_mode::add}});
            neutrino::layer_id m_front = declare_layer();
            neutrino::line_params m_stroke{.width = 2.0f * ball_radius,
                                           .width_gradient = {neutrino::color{255, 120, 40}},
                                           .ends = neutrino::line_end::round};
            neutrino::render_pos m_ball{60.0f, 60.0f};
            neutrino::render_pos m_drawn_to{60.0f, 60.0f};
            float m_vx = 260.0f;
            float m_vy = 0.0f;
            float m_time = 0.0f;
            float m_faded_at = 0.0f;
    };

    const tutorials::registration card{{
        .part = 54,
        .title = "Leave a fading trail",
        .summary = "A bouncing ball's glowing tail, faded in steps",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <trail_scene>(); }}};
}
