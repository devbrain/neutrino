//
// How-to > Panels and menus, recipe 21: Draw a bevelled panel and a button that presses.
//
// A window in the Windows 3.1 style on a teal desktop: a navy title bar, a sunken display that
// shows the last order, three buttons and a status bar of sunken cells. A button is pressed in
// while the mouse button is held with the pointer on it, and gives its order when the mouse
// button is let go over it; sliding off first gives none.
//
// Controls: click Move, Fight or Rest; Escape goes back to the cards.
//

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include "panels.hh"

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace {
    using namespace panels;

    struct button {
        neutrino::rect area;
        std::string_view label;
        bool pressed = false;   // pressed on, and held down with the pointer on it
    };

    class bevel_button_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                const neutrino::render_pos p = in.pointer().render;
                // A press picks the button under the pointer, and only that one presses in. A click
                // is its release over it: sliding off before letting go cancels it, and a press
                // that began elsewhere clicks nothing.
                if (in.pressed(neutrino::mouse_button::left)) {
                    m_armed = button_at(p);
                }
                for (std::size_t i = 0; i < m_buttons.size(); ++i) {
                    button& b = m_buttons[i];
                    const bool mine = m_armed == i && over(b.area, p);
                    b.pressed = mine && in.held(neutrino::mouse_button::left);
                    if (mine && in.released(neutrino::mouse_button::left)) {
                        m_message = std::string(b.label) + " ordered";
                    }
                }
                if (in.released(neutrino::mouse_button::left)) {
                    m_armed.reset();
                }
            }

            void render() override {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, desktop);

                // A raised window: a black frame, a bevel inside it, a title bar.
                const neutrino::rect window{120, 50, 400, 240};
                neutrino::draw_rect_fill(window, face);
                neutrino::draw_rect(window, black);
                draw_bevel(neutrino::rect{window.x + 1, window.y + 1, window.w - 2, window.h - 2}, 2, light, shade);
                neutrino::draw_rect_fill(neutrino::rect{window.x + 4, window.y + 4, window.w - 8, 20}, navy);
                neutrino::draw_text(neutrino::point{window.x + window.w / 2, window.y + 6}, "Army orders", m_font,
                                    {.align = neutrino::text_align::center});

                // A sunken display: the same bevel, colours swapped.
                const neutrino::rect display{window.x + 16, window.y + 40, window.w - 32, 110};
                neutrino::draw_rect_fill(display, neutrino::color{20, 40, 30});
                draw_bevel(display, 2, shade, light);
                neutrino::draw_text(neutrino::point{display.x + 12, display.y + 12}, m_message, m_font,
                                    {.color = neutrino::color{120, 255, 140}});

                for (const button& b : m_buttons) {
                    draw_button(b);
                }

                // A status bar: a raised strip of sunken cells.
                const neutrino::rect bar{window.x + 4, window.y + window.h - 30, window.w - 8, 26};
                draw_bevel(bar, 1, light, shade);
                const std::array <std::string_view, 3> cells{"Turn 12", "Gold 340", "Army 4/8"};
                for (std::size_t i = 0; i < cells.size(); ++i) {
                    const neutrino::rect cell{bar.x + 4 + static_cast <int>(i) * 130, bar.y + 3, 124, bar.h - 6};
                    draw_bevel(cell, 1, shade, light);
                    neutrino::draw_text(neutrino::point{cell.x + 6, cell.y + 2}, cells[i], m_font, {.color = black});
                }
            }

        private:
            [[nodiscard]] std::optional <std::size_t> button_at(neutrino::render_pos p) const {
                for (std::size_t i = 0; i < m_buttons.size(); ++i) {
                    if (over(m_buttons[i].area, p)) {
                        return i;
                    }
                }
                return std::nullopt;
            }

            // Pressed, the bevel's colours swap and the label moves a pixel right and down.
            void draw_button(const button& b) {
                neutrino::draw_rect_fill(b.area, face);
                neutrino::draw_rect(b.area, black);
                const neutrino::rect in{b.area.x + 1, b.area.y + 1, b.area.w - 2, b.area.h - 2};
                if (b.pressed) {
                    draw_bevel(in, 2, shade, light);
                } else {
                    draw_bevel(in, 2, light, shade);
                }
                const int push = b.pressed ? 1 : 0;
                const neutrino::point at{b.area.x + b.area.w / 2 + push, b.area.y + (b.area.h - 16) / 2 + push};
                neutrino::draw_text(at, b.label, m_font, {.color = black, .align = neutrino::text_align::center});
            }

            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            std::array <button, 3> m_buttons{{{{152, 212, 100, 30}, "Move"},
                                              {{270, 212, 100, 30}, "Fight"},
                                              {{388, 212, 100, 30}, "Rest"}}};
            std::optional <std::size_t> m_armed;   // the button the held press began on
            std::string m_message = "Choose an order";
    };

    const tutorials::registration card{{
        .part = 21,
        .title = "A bevelled panel and a button",
        .summary = "A Windows 3.1 window whose buttons press in",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <bevel_button_scene>();
        }}};
}
