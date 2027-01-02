//
// How-to > Panels and menus, recipe 27: Draw a group box and tabs.
//
// A Windows 3.1 window with three tabs, Army, City and Spells. The chosen tab is drawn last and
// larger, over the top edge of its page, and so joins it. On the page, two etched frames, each
// with its title in a gap of its top edge and a short table inside.
//
// Controls: click a tab; Escape goes back to the cards.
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
#include <string_view>
#include <utility>

namespace {
    using namespace panels;

    struct tab_page {
        std::string_view tab;
        std::string_view left_title;
        std::string_view left_text;
        std::string_view right_title;
        std::string_view right_text;
    };

    constexpr std::array <tab_page, 3> pages{{
        {"Army", "Strength", "Knights   4\nArchers   6\nScouts    2\nMoves     3 of 5",
         "Orders", "Hold the bridge\nuntil relieved.\nDo not pursue."},
        {"City", "Production", "Pikemen   3 turns\nArchers   4 turns\nWalls     8 turns\nTemple   12 turns",
         "Defence", "Garrison  5\nTowers    2\nWalls     none\nMorale    high"},
        {"Spells", "Known", "Fireball\nTeleport\nHeal\nFog", "Mana", "38 of 50\n+4 a turn"},
    }};

    class group_box_tabs_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                if (in.pressed(neutrino::mouse_button::left)) {
                    for (std::size_t i = 0; i < pages.size(); ++i) {
                        if (over(tab_area(i), in.pointer().render)) {
                            m_selected = i;
                        }
                    }
                }
            }

            void render() override {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, desktop);
                const neutrino::rect window{60, 55, 520, 250};
                neutrino::draw_rect_fill(window, face);
                neutrino::draw_rect(window, black);
                draw_bevel(neutrino::rect{window.x + 1, window.y + 1, window.w - 2, window.h - 2}, 2, light, shade);

                // The tabs not chosen, then the page, then the chosen tab over the page's edge.
                for (std::size_t i = 0; i < pages.size(); ++i) {
                    if (i != m_selected) {
                        draw_tab(tab_area(i), pages[i].tab, false);
                    }
                }
                draw_bevel(page_area, 2, light, shade);
                draw_tab(tab_area(m_selected), pages[m_selected].tab, true);

                const tab_page& p = pages[m_selected];
                draw_group_box(neutrino::rect{page_area.x + 16, page_area.y + 20, 216, 150}, p.left_title, p.left_text);
                draw_group_box(neutrino::rect{page_area.x + 248, page_area.y + 20, 224, 150}, p.right_title,
                               p.right_text);
            }

        private:
            static constexpr neutrino::rect page_area{76, 95, 488, 194};

            [[nodiscard]] static neutrino::rect tab_area(std::size_t i) {
                return {page_area.x + 4 + static_cast <int>(i) * 84, page_area.y - 26, 84, 26};
            }

            // A tab: a bevel on its top and sides, open at the bottom. The chosen one is two
            // pixels larger to the sides and below, three above, and covers the page's top edge
            // beneath it.
            void draw_tab(neutrino::rect r, std::string_view label, bool chosen) {
                if (chosen) {
                    r = neutrino::rect{r.x - 2, r.y - 3, r.w + 4, r.h + 5};
                }
                const int x1 = r.x + r.w - 1;
                const int y1 = r.y + r.h - 1;
                neutrino::draw_rect_fill(r, face);
                neutrino::draw_line(r.x, r.y + 2, r.x, y1, light);          // left
                neutrino::draw_line(r.x + 1, r.y + 1, r.x + 1, y1, light);
                neutrino::draw_line(r.x + 2, r.y, x1 - 2, r.y, light);      // top
                neutrino::draw_line(r.x + 2, r.y + 1, x1 - 2, r.y + 1, light);
                neutrino::draw_line(x1, r.y + 2, x1, y1, black);             // right
                neutrino::draw_line(x1 - 1, r.y + 1, x1 - 1, y1, shade);
                if (!chosen) {
                    neutrino::draw_line(r.x, y1, x1, y1, light);              // the page's edge runs under it
                }
                neutrino::draw_text(neutrino::point{r.x + r.w / 2, r.y + (chosen ? 6 : 5)}, label, m_font,
                                    {.color = black, .align = neutrino::text_align::center});
            }

            // An etched frame -- a dark line with a light one beside it -- whose top edge
            // breaks where the title is.
            void draw_group_box(neutrino::rect r, std::string_view title, std::string_view text) {
                const neutrino::dim t = neutrino::measure(title, m_font);
                const int top = r.y + t.height / 2;
                const int gap_from = r.x + 8;
                const int gap_to = gap_from + t.width + 8;
                const int x1 = r.x + r.w - 2;
                const int y1 = r.y + r.h - 2;
                for (const auto& [d, c] : {std::pair{0, shade}, std::pair{1, light}}) {
                    neutrino::draw_line(r.x + d, top + d, gap_from, top + d, c);          // top, left of the title
                    neutrino::draw_line(gap_to, top + d, x1 + d, top + d, c);             // top, right of it
                    neutrino::draw_line(r.x + d, top + d, r.x + d, y1 + d, c);            // left
                    neutrino::draw_line(r.x + d, y1 + d, x1 + d, y1 + d, c);              // bottom
                    neutrino::draw_line(x1 + d, top + d, x1 + d, y1 + d, c);              // right
                }
                neutrino::draw_text(neutrino::point{gap_from + 4, r.y}, title, m_font, {.color = black});
                neutrino::draw_text(neutrino::point{r.x + 14, r.y + t.height + 10}, text, m_font, {.color = black});
            }

            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            std::size_t m_selected = 0;
    };

    const tutorials::registration card{{
        .part = 27,
        .title = "Draw a group box and tabs",
        .summary = "Etched frames, and tabs with the chosen raised",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <group_box_tabs_scene>();
        }}};
}
