//
// How-to > Panels and menus, recipe 26: Show a tooltip that stays on screen.
//
// An inventory of four rows of slots holding five items from the tutorials' sprite sheet. When
// the pointer has rested on a slot with an item for half a second, a wooden sign names it: above
// the slot, or below it when there is no room above, moved sideways to stay on the screen, its
// tip still pointing at the slot.
//
// Controls: point at a slot; Escape goes back to the cards.
//

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/program_folder.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/image.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include "panels.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>

namespace {
    using namespace panels;

    struct item {
        neutrino::rect cell;   // where its picture is on the sheet
        std::string_view name;
        std::string_view about;
    };

    constexpr std::array <item, 5> items{{
        {{64, 112, 16, 16}, "Gold coin", "Worth 10 gold.\nSpend it in town."},
        {{96, 32, 16, 16}, "Radish", "Restores 5 health."},
        {{144, 64, 16, 16}, "Wild berry", "Tastes of summer.\nRestores 2 health."},
        {{80, 64, 16, 16}, "Bomb", "Opens cracked walls.\nKeep away from fire."},
        {{64, 64, 16, 16}, "Arrow", "Ammunition for the bow."},
    }};

    [[nodiscard]] neutrino::image_atlas item_pictures() {
        const neutrino::image sheet =
            neutrino::load_image(neutrino::program_folder() / "assets" / "arcade_platformer.png");
        std::array <neutrino::rect, items.size()> cells;
        for (std::size_t i = 0; i < items.size(); ++i) {
            cells[i] = items[i].cell;
        }
        return neutrino::build_atlas(neutrino::slice_image(sheet, cells));
    }

    [[nodiscard]] neutrino::atlas load_items() {
        return neutrino::atlas::create(item_pictures(), neutrino::atlas_texture_format::automatic,
                                       neutrino::texture_filter::nearest, item_pictures);
    }

    class tooltip_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                std::optional <std::size_t> under;
                for (std::size_t i = 0; i < slot_count; ++i) {
                    if (over(slot(i), in.pointer().render)) {
                        under = i;
                    }
                }
                // The tip waits until the pointer has rested on one slot for a moment.
                m_hover_time = under == m_hovered ? m_hover_time + dt.count() : 0.0f;
                m_hovered = under;
            }

            void render() override {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{40, 34, 30});
                for (std::size_t i = 0; i < slot_count; ++i) {
                    const neutrino::rect r = slot(i);
                    const bool lit = m_hovered == i;
                    neutrino::draw_rect_fill(r, lit ? neutrino::color{90, 76, 60} : neutrino::color{64, 54, 44});
                    neutrino::draw_rect(r, neutrino::color{20, 16, 12});
                    if (const auto what = item_in(i)) {
                        neutrino::draw_picture(neutrino::rect{r.x + 8, r.y + 8, r.w - 16, r.h - 16},
                                               m_pictures.address(*what));
                    }
                }
                if (m_hovered && m_hover_time >= 0.5f) {
                    if (const auto what = item_in(*m_hovered)) {
                        draw_tooltip(slot(*m_hovered), items[*what]);
                    }
                }
            }

        private:
            static constexpr std::size_t columns = 9;
            static constexpr std::size_t slot_count = 36;

            [[nodiscard]] static neutrino::rect slot(std::size_t i) {
                return {14 + static_cast <int>(i % columns) * 70, 8 + static_cast <int>(i / columns) * 70, 60, 60};
            }

            // The demo's inventory: the five items and two empty slots, over and over.
            [[nodiscard]] static std::optional <std::size_t> item_in(std::size_t slot) {
                const std::size_t what = slot % 7;
                return what < items.size() ? std::optional <std::size_t>{what} : std::nullopt;
            }

            // Centred above `target`; below it if there is no room above; moved sideways to stay
            // on screen. The tip stays over the target.
            void draw_tooltip(neutrino::rect target, const item& it) {
                constexpr int margin = 4;
                constexpr int gap = 10;   // between the target and the box: room for the tip
                const neutrino::dim screen = neutrino::render_size();
                const neutrino::dim name = neutrino::measure(it.name, m_font);
                const neutrino::dim about = neutrino::measure(it.about, m_font);
                const int w = std::max(name.width, about.width) + 20;
                const int h = name.height + about.height + 22;

                const int centre_x = target.x + target.w / 2;
                int y = target.y - gap - h;
                const bool below = y < margin;
                if (below) {
                    y = target.y + target.h + gap;
                }
                const int x = std::clamp(centre_x - w / 2, margin, screen.width - margin - w);
                const neutrino::rect box{x, y, w, h};

                // A wooden sign: planks, a bevel, a tip pointing at the target.
                const neutrino::color wood{168, 112, 60};
                const float tip_x = static_cast <float>(std::clamp(centre_x, x + 12, x + w - 12));
                const float base_y = static_cast <float>(below ? box.y : box.y + box.h);
                const float tip_y = base_y + (below ? -static_cast <float>(gap) : static_cast <float>(gap));
                const std::array <neutrino::render_pos, 3> tip{{{tip_x - 8.0f, base_y}, {tip_x + 8.0f, base_y},
                                                                {tip_x, tip_y}}};
                neutrino::fill_polygon(tip, wood * 0.7f);
                neutrino::draw_rect_fill(box, wood);
                for (int py = box.y + 10; py < box.y + box.h; py += 10) {
                    neutrino::draw_line(box.x + 2, py, box.x + box.w - 3, py, wood * 0.85f);
                }
                neutrino::draw_rect(box, neutrino::color{40, 24, 10});
                draw_bevel(neutrino::rect{box.x + 1, box.y + 1, box.w - 2, box.h - 2}, 1, wood * 1.3f, wood * 0.6f);
                neutrino::draw_text(neutrino::point{box.x + 10, box.y + 8}, it.name, m_font,
                                    {.color = neutrino::color{255, 236, 170}});
                neutrino::draw_text(neutrino::point{box.x + 10, box.y + 14 + name.height}, it.about, m_font,
                                    {.color = neutrino::color{40, 24, 10}});
            }

            neutrino::atlas m_pictures = load_items();
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            std::optional <std::size_t> m_hovered;
            float m_hover_time = 0.0f;   // seconds on m_hovered
    };

    const tutorials::registration card{{
        .part = 26,
        .title = "A tooltip that stays on screen",
        .summary = "A sign over the hovered slot, kept on the screen",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <tooltip_scene>(); }}};
}
