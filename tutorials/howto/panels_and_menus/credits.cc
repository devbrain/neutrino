//
// How-to > Panels and menus, recipe 25: Roll the credits.
//
// Two dark windows of the same credits, each line faded through the alpha of its text colour.
// In the left one the lines rise through the window, cut off at its edges by the clip, and fade
// as they near an edge; they go round again. In the right one they stand still: each fades in a
// quarter of a second after the one above, and they fade out in the same order, every 8 s.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include "panels.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace {
    using namespace panels;

    struct credit {
        std::string_view text;
        bool heading;
    };

    constexpr std::array <credit, 14> credits{{
        {"DESIGN", true}, {"Mira Holt", false}, {"Tomas Brandt", false},
        {"PROGRAMMING", true}, {"Lena Ott", false}, {"Ravi Sen", false}, {"June Park", false},
        {"ART", true}, {"Otto Weil", false},
        {"MUSIC", true}, {"Clara Voss", false},
        {"TESTING", true}, {"Everyone", false}, {"Thank you for playing", false},
    }};

    class credits_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
                m_scroll += 24.0f * dt.count();   // render pixels a second
                if (m_scroll > static_cast <float>(scroll_window.h + credits_height())) {
                    m_scroll = 0.0f;   // round again
                }
            }

            void render() override {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{12, 10, 24});
                draw_scrolling(scroll_window, m_scroll);
                draw_staggered(stagger_window, std::fmod(m_time, 8.0f));
            }

        private:
            static constexpr neutrino::rect scroll_window{40, 40, 260, 280};
            static constexpr neutrino::rect stagger_window{340, 40, 260, 280};
            static constexpr float fade_zone = 32.0f;   // render pixels at each edge

            [[nodiscard]] static int line_height(const credit& c) { return c.heading ? 30 : 20; }

            [[nodiscard]] static int credits_height() {
                int h = 0;
                for (const credit& c : credits) {
                    h += line_height(c);
                }
                return h;
            }

            void draw_line_of(const credit& c, neutrino::point at, float alpha) {
                neutrino::color colour = c.heading ? neutrino::color{240, 190, 80} : neutrino::colors::white;
                colour.a = static_cast <std::uint8_t>(255.0f * std::clamp(alpha, 0.0f, 1.0f));
                neutrino::draw_text(at, c.text, m_font, {.color = colour, .align = neutrino::text_align::center});
            }

            // The lines rise through the window, cut off at its edges by the clip; each fades
            // as its middle nears an edge.
            void draw_scrolling(neutrino::rect window, float scroll) {
                neutrino::draw_rect(window, neutrino::color{60, 60, 90});
                const float top = static_cast <float>(window.y);
                const float bottom = static_cast <float>(window.y + window.h);
                neutrino::painter_state s = neutrino::get_painter_state();
                s.clip = window;
                WITH_STATE(s) {
                    float y = bottom - scroll;
                    for (const credit& c : credits) {
                        const float text_y = y + (c.heading ? 10.0f : 0.0f);
                        if (text_y + 16.0f > top && text_y < bottom) {                 // only what shows
                            const float middle = text_y + 8.0f;
                            const float edge = std::min(middle - top, bottom - middle);
                            draw_line_of(c, neutrino::point{window.x + window.w / 2, static_cast <int>(text_y)},
                                         edge / fade_zone);
                        }
                        y += static_cast <float>(line_height(c));
                    }
                }
            }

            // Warlords' intro: the lines stand still and come in one after another, then go.
            void draw_staggered(neutrino::rect window, float t) {
                neutrino::draw_rect(window, neutrino::color{60, 60, 90});
                constexpr float stagger = 0.25f;   // between two lines
                constexpr float fade = 0.5f;
                constexpr float stay = 3.0f;
                int y = window.y + 12;
                for (std::size_t i = 0; i < credits.size(); ++i) {
                    const float start = static_cast <float>(i) * stagger;
                    const float in = (t - start) / fade;
                    const float out = (t - start - stay) / fade;
                    draw_line_of(credits[i], neutrino::point{window.x + window.w / 2, y + (credits[i].heading ? 4 : 0)},
                                 std::min(in, 1.0f - out));
                    y += credits[i].heading ? 22 : 16;
                }
            }

            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_scroll = 0.0f;
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 25,
        .title = "Roll the credits",
        .summary = "Rising credits, and lines fading in by turns",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <credits_scene>(); }}};
}
