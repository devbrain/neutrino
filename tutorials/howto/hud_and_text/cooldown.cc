//
// How-to > HUD and text, recipe 12: Show a cooldown as a pie that fills
//
// Four abilities, Q, W, E and R, each drawn twice. Above, a round icon: a dark disc that the
// charge fills clockwise from twelve o'clock, glowing when it is ready. Below, a square icon
// under a dark shadow that unwinds clockwise, cut to the icon by the clip, with the seconds
// left in its corner. A timer stands in for the player: it uses each ability two seconds after
// it is ready.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include "screen.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace {
    using namespace hud_and_text;

    // A pie from twelve o'clock, clockwise, `from` to `to` of the way round (0..1).
    void fill_pie(neutrino::render_pos centre, float radius, float from, float to, neutrino::color c) {
        if (to - from >= 1.0f) {
            neutrino::fill_polygon(neutrino::ellipse(centre, radius, radius), c);
            return;
        }
        if (to <= from) {
            return;
        }
        std::vector <neutrino::render_pos> points = neutrino::arc(centre, radius, -90.0f + 360.0f * from,
                                                                  -90.0f + 360.0f * to);
        points.push_back(centre);
        neutrino::fill_polygon(points, c);
    }

    struct ability {
        const char* key;
        float cooldown;      // seconds
        float left = 0.0f;   // seconds until it is ready again
        neutrino::color colour;

        [[nodiscard]] float charged() const { return 1.0f - left / cooldown; }   // 0..1
    };

    class cooldown_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
                for (ability& a : m_abilities) {
                    a.left = std::max(0.0f, a.left - dt.count());
                }
                // The demo: each ability is used again two seconds after it is ready.
                for (std::size_t i = 0; i < m_abilities.size(); ++i) {
                    ability& a = m_abilities[i];
                    m_idle[i] = a.left > 0.0f ? 0.0f : m_idle[i] + dt.count();
                    if (m_idle[i] >= 2.0f) {
                        a.left = a.cooldown;
                    }
                }
            }

            void render() override {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{30, 34, 48});
                for (std::size_t i = 0; i < m_abilities.size(); ++i) {
                    const float x = 120.0f + 130.0f * static_cast <float>(i);
                    draw_round_cooldown(neutrino::render_pos{x, 110.0f}, m_abilities[i]);
                    draw_square_cooldown(neutrino::rect{static_cast <int>(x) - 32, 210, 64, 64}, m_abilities[i]);
                }
            }

        private:
            // A dark disc that the charge fills clockwise; ready, it glows.
            void draw_round_cooldown(neutrino::render_pos c, const ability& a) {
                constexpr float r = 36.0f;
                const bool ready = a.left <= 0.0f;
                if (ready) {
                    const float pulse = 0.5f + 0.5f * std::sin(m_time * 6.0f);
                    fill_pie(c, r + 4.0f + 3.0f * pulse, 0.0f, 1.0f, a.colour * 0.5f);
                }
                fill_pie(c, r, 0.0f, 1.0f, neutrino::color{14, 16, 24});
                fill_pie(c, r, 0.0f, a.charged(), ready ? a.colour : a.colour * 0.55f);
                neutrino::draw_text(neutrino::point{static_cast <int>(c.x), static_cast <int>(c.y) - 16}, a.key,
                                    m_font, {.align = neutrino::text_align::center, .scale = 2.0f});
            }

            // A square icon under a shadow that unwinds clockwise; the clip keeps the
            // shadow's pie, larger than the icon, inside it.
            void draw_square_cooldown(neutrino::rect icon, const ability& a) {
                neutrino::draw_rect_fill(icon, a.colour);
                neutrino::draw_text(neutrino::point{icon.x + icon.w / 2, icon.y + icon.h / 2 - 16}, a.key, m_font,
                                    {.color = neutrino::color{20, 20, 30}, .align = neutrino::text_align::center,
                                     .scale = 2.0f});
                if (a.left > 0.0f) {
                    const neutrino::render_rect box = neutrino::to_render_rect(icon);
                    const neutrino::render_pos centre{box.x + box.w / 2.0f, box.y + box.h / 2.0f};
                    neutrino::painter_state s = neutrino::get_painter_state();
                    s.clip = icon;
                    WITH_STATE(s) {
                        fill_pie(centre, static_cast <float>(icon.w), a.charged(), 1.0f, neutrino::color{0, 0, 0, 170});
                    }
                    const std::string seconds = std::to_string(static_cast <int>(std::ceil(a.left)));
                    neutrino::draw_text(neutrino::point{icon.x + icon.w - 4, icon.y + icon.h - 20}, seconds, m_font,
                                        {.align = neutrino::text_align::right});
                }
                neutrino::draw_rect(icon, neutrino::color{230, 230, 240});
            }

            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            std::array <ability, 4> m_abilities{{
                {"Q", 3.0f, 0.0f, neutrino::color{90, 170, 250}},
                {"W", 5.0f, 2.2f, neutrino::color{250, 150, 60}},
                {"E", 4.0f, 2.9f, neutrino::color{120, 220, 120}},
                {"R", 8.0f, 7.0f, neutrino::color{220, 110, 230}},
            }};
            std::array <float, 4> m_idle{};   // seconds each has been ready
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 12,
        .title = "A cooldown as a pie that fills",
        .summary = "Round and square icons that fill clockwise",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <cooldown_scene>(); }}};
}
