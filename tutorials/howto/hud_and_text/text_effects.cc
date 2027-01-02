//
// How-to > HUD and text, recipe 17: Give text a shadow or an outline, and align it
//
// Over blue and grey stripes, three titles: PLAIN, hard to read; SHADOW, drawn again in black
// one font pixel down and right; OUTLINE, drawn again in a dark colour at the eight neighbours.
// Below them one sentence in three boxes, wrapped to the box and aligned left, centred and
// right, each block centred from top to bottom; at the bottom a table of names aligned left
// and scores aligned right.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include "screen.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace {
    using namespace hud_and_text;

    class text_effects_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                }
            }

            void render() override {
                draw_busy_backdrop();

                const neutrino::text_params title{.color = neutrino::color{255, 214, 90},
                                                  .align = neutrino::text_align::center, .scale = 3.0f};
                neutrino::draw_text(neutrino::point{110, 24}, "PLAIN", m_font, title);
                // A drop shadow: the text in black one font pixel down and right, then the text.
                draw_text_shadowed(neutrino::point{320, 24}, "SHADOW", title);
                // An outline: the text in a dark colour at the eight neighbours, then the text.
                draw_text_outlined(neutrino::point{530, 24}, "OUTLINE", title, neutrino::color{40, 10, 60});

                // Aligned in a box, and centred in it from top to bottom.
                const std::string_view words = "Each line of this text is aligned within the box.";
                const std::array <neutrino::text_align, 3> aligns{neutrino::text_align::left,
                                                                  neutrino::text_align::center,
                                                                  neutrino::text_align::right};
                for (std::size_t i = 0; i < aligns.size(); ++i) {
                    const neutrino::rect box{20 + static_cast <int>(i) * 205, 100, 190, 110};
                    draw_text_in_box(box, words, {.align = aligns[i]});
                }

                // A table: names left-aligned, numbers right-aligned on one edge.
                const std::array <std::pair <std::string_view, int>, 3> rows{
                    {{"ACE", 125000}, {"ZED", 98250}, {"KIT", 7400}}};
                const neutrino::rect table{180, 236, 280, 96};
                neutrino::draw_rect_fill(table, neutrino::color{0, 0, 0, 190});
                for (std::size_t i = 0; i < rows.size(); ++i) {
                    const int y = table.y + 12 + static_cast <int>(i) * 26;
                    neutrino::draw_text(neutrino::point{table.x + 16, y}, rows[i].first, m_font);
                    neutrino::draw_text(neutrino::point{table.x + table.w - 16, y}, std::to_string(rows[i].second),
                                        m_font, {.align = neutrino::text_align::right});
                }
            }

        private:
            void draw_text_shadowed(neutrino::point at, std::string_view text, const neutrino::text_params& p) {
                const int px = static_cast <int>(p.scale);   // one font pixel
                neutrino::text_params shadow = p;
                shadow.color = neutrino::color{0, 0, 0, 200};
                neutrino::draw_text(neutrino::point{at.x + px, at.y + px}, text, m_font, shadow);
                neutrino::draw_text(at, text, m_font, p);
            }

            void draw_text_outlined(neutrino::point at, std::string_view text, const neutrino::text_params& p,
                                    neutrino::color outline) {
                const int px = static_cast <int>(p.scale);
                neutrino::text_params edge = p;
                edge.color = outline;
                for (int dy = -px; dy <= px; dy += px) {
                    for (int dx = -px; dx <= px; dx += px) {
                        if (dx != 0 || dy != 0) {
                            neutrino::draw_text(neutrino::point{at.x + dx, at.y + dy}, text, m_font, edge);
                        }
                    }
                }
                neutrino::draw_text(at, text, m_font, p);
            }

            // The text wrapped to the box's width, each line aligned as `p` says, the block
            // centred from top to bottom.
            void draw_text_in_box(neutrino::rect box, std::string_view text, const neutrino::text_params& p) {
                constexpr int pad = 8;
                const neutrino::rect inner{box.x + pad, box.y + pad, box.w - 2 * pad, box.h - 2 * pad};
                const neutrino::dim size = neutrino::measure(text, m_font, p, inner.w);
                neutrino::draw_rect_fill(box, neutrino::color{0, 0, 0, 190});
                neutrino::draw_rect(box, neutrino::color{140, 150, 190});
                const neutrino::rect block{inner.x, inner.y + (inner.h - size.height) / 2, inner.w, size.height};
                neutrino::draw_text(block, text, m_font, p);
            }

            // Sixteen stripes, 40 units wide, blue and grey in turn.
            void draw_busy_backdrop() {
                for (int i = 0; i < 16; ++i) {
                    const auto shade = static_cast <std::uint8_t>(60 + (i % 2) * 50);
                    neutrino::draw_rect_fill(neutrino::rect{i * 40, 0, 40, screen_h},
                                             neutrino::color{shade, static_cast <std::uint8_t>(shade + 40), 160});
                }
            }

            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
    };

    const tutorials::registration card{{
        .part = 17,
        .title = "Shadow, outline and align text",
        .summary = "Text over a busy picture; in boxes and columns",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <text_effects_scene>();
        }}};
}
