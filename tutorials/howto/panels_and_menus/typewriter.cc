//
// How-to > Panels and menus, recipe 24: Type out dialogue letter by letter.
//
// An old man's words appear in a speech box over green hills, a character every 0.03 s, with a
// beat of 0.3 s after each sentence. The whole text is wrapped once, when it is said, so a word
// never jumps to the next line while it is typed. Space shows the rest at once; when all is
// shown, an arrow blinks, and Space goes on to what he says next.
//
// Controls: Space hurries the text, or goes on when it is all shown; Escape goes back to the
// cards.
//

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include "panels.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

namespace {
    using namespace panels;

    // What the old man says, a page at a time.
    constexpr std::array <std::string_view, 3> speech{
        "The road north is not safe after dark! Take this lantern. The cave past the river "
        "holds the first of the three keys; bring all three to the old tower.",
        "The second key lies under the ice of the mountain lake. Cross before the thaw, and do "
        "not trust the ferryman.",
        "Nobody has seen the third key in a hundred years. Some say the tower keeps it itself."};

    // The index after the character at `i`; UTF-8 continuation bytes are 10xxxxxx.
    [[nodiscard]] std::size_t next_char(std::string_view s, std::size_t i) {
        ++i;
        while (i < s.size() && (static_cast <unsigned char>(s[i]) & 0xC0) == 0x80) {
            ++i;
        }
        return i;
    }

    class typewriter_scene final : public neutrino::base_scene {
        public:
            typewriter_scene() {
                say(speech[m_said]);
            }

            // Breaks the whole text into lines once, so a word never jumps to the next line while
            // it is typed; the page holds the lines joined by '\n'.
            void say(std::string_view text) {
                m_page.clear();
                for (const neutrino::line_range& l : neutrino::wrap(text, m_font, text_area.w, m_params)) {
                    if (!m_page.empty()) {
                        m_page += '\n';
                    }
                    m_page.append(text.substr(l.begin, l.end - l.begin));
                }
                m_shown = 0;
                m_clock = 0.0f;
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
                if (in.pressed(neutrino::key::space)) {
                    if (m_shown < m_page.size()) {
                        m_shown = m_page.size();   // the player hurries it
                    } else {
                        m_said = (m_said + 1) % speech.size();   // the player goes on
                        say(speech[m_said]);
                    }
                }
                m_clock += dt.count();
                while (m_shown < m_page.size() && m_clock >= seconds_per_char) {
                    m_clock -= seconds_per_char;
                    const char c = m_page[m_shown];
                    m_shown = next_char(m_page, m_shown);
                    if (c == '.' || c == '!' || c == '?') {
                        m_clock -= 0.3f;   // a beat after a sentence
                    }
                }
            }

            void render() override {
                draw_backdrop();

                const neutrino::rect box{text_area.x - 16, text_area.y - 14, text_area.w + 32, 104};
                neutrino::draw_rect_fill(box, neutrino::color{10, 12, 30, 230});
                neutrino::draw_rect(box, neutrino::colors::white);
                neutrino::draw_rect_fill(neutrino::rect{box.x + 12, box.y - 12, 96, 22}, neutrino::color{170, 40, 50});
                neutrino::draw_text(neutrino::point{box.x + 60, box.y - 9}, "OLD MAN", m_font,
                                    {.align = neutrino::text_align::center});

                neutrino::draw_text(neutrino::point{text_area.x, text_area.y},
                                    std::string_view(m_page).substr(0, m_shown), m_font, m_params);

                // All shown: a blinking arrow asks for the next page.
                if (m_shown == m_page.size() && std::fmod(m_time, 0.6f) < 0.4f) {
                    const float x = static_cast <float>(box.x + box.w - 24);
                    const float y = static_cast <float>(box.y + box.h - 18);
                    const std::array <neutrino::render_pos, 3> arrow{{{x, y}, {x + 12, y}, {x + 6, y + 8}}};
                    neutrino::fill_polygon(arrow, neutrino::colors::white);
                }
            }

        private:
            void draw_backdrop() {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{70, 110, 170});
                neutrino::draw_rect_fill(neutrino::rect{0, 280, screen_w, screen_h - 280},
                                         neutrino::color{60, 110, 60});
                neutrino::fill_polygon(neutrino::ellipse(neutrino::render_pos{150.0f, 250.0f}, 260.0f, 110.0f),
                                       neutrino::color{70, 130, 70});
                neutrino::fill_polygon(neutrino::ellipse(neutrino::render_pos{520.0f, 270.0f}, 280.0f, 100.0f),
                                       neutrino::color{60, 110, 60});
            }

            static constexpr float seconds_per_char = 0.03f;
            static constexpr neutrino::rect text_area{56, 238, 528, 80};

            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            neutrino::text_params m_params{.line_spacing = 6};
            std::string m_page;
            std::size_t m_shown = 0;   // bytes of m_page shown
            std::size_t m_said = 0;    // which of the speech's pages m_page holds
            float m_clock = 0.0f;
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 24,
        .title = "Type dialogue letter by letter",
        .summary = "A steady pace, a beat after each sentence",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <typewriter_scene>();
        }}};
}
