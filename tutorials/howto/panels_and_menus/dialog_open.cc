//
// How-to > Panels and menus, recipe 23: Open a dialog from its middle.
//
// One value, m_open, goes from 0 to 1 in 0.2 s and back, and two dialogs show it. The left one
// is drawn at full size through a clip: a band round its middle, m_open of its height, so it is
// uncovered. The right one is drawn once into an on-demand layer of its own, and the layer is
// squashed about the dialog's middle, so the dialog grows out of a line. A timer drives it: it
// opens at 0.5 s, closes 2 s later, and does it again every 4 s.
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
#include <cmath>
#include <memory>
#include <string_view>

namespace {
    using namespace panels;

    void draw_dialog(neutrino::rect r, neutrino::font_id font, std::string_view title) {
        neutrino::draw_rect_fill(r, neutrino::color{28, 30, 54});
        neutrino::draw_rect(r, neutrino::color{240, 190, 80});
        neutrino::draw_rect(neutrino::rect{r.x + 2, r.y + 2, r.w - 4, r.h - 4}, neutrino::color{170, 110, 40});
        neutrino::draw_text(neutrino::point{r.x + r.w / 2, r.y + 14}, title, font,
                            {.color = neutrino::color{250, 214, 120}, .align = neutrino::text_align::center,
                             .scale = 2.0f});
        neutrino::draw_text(neutrino::rect{r.x + 20, r.y + 56, r.w - 40, 80},
                            "Quit to the main menu? Your progress since the last save is lost.", font);
        const neutrino::rect ok{r.x + r.w / 2 - 40, r.y + r.h - 44, 80, 28};
        neutrino::draw_rect_fill(ok, neutrino::color{170, 110, 40});
        neutrino::draw_text(neutrino::point{ok.x + ok.w / 2, ok.y + 6}, "OK", font,
                            {.align = neutrino::text_align::center});
    }

    class dialog_open_scene final : public neutrino::base_scene {
        public:
            static constexpr float open_seconds = 0.2f;

            void open() { m_wanted = 1.0f; }
            void close() { m_wanted = 0.0f; }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                // The demo: open at 0.5 s, close 2 s later, and again.
                m_time += dt.count();
                if (std::fmod(m_time, 4.0f) >= 0.5f && std::fmod(m_time, 4.0f) < 2.5f) {
                    open();
                } else {
                    close();
                }

                const float step = dt.count() / open_seconds;
                m_open = m_wanted > m_open ? std::min(m_wanted, m_open + step) : std::max(m_wanted, m_open - step);

                // The layer way: the dialog's layer squashed about the dialog's middle.
                neutrino::layer_style& s = style_of(m_dialog);
                s.scale = neutrino::layer_scale{1.0f, m_open};
                s.pivot = neutrino::render_delta{right_box.x + right_box.w / 2.0f, right_box.y + right_box.h / 2.0f};
            }

            void render() override {
                draw_backdrop();
                draw_dialog_clipped(left_box, m_open);

                // The layer way: the dialog is drawn once and kept; only its style changes.
                if (neutrino::needs_redraw(m_dialog)) {
                    WITH_LAYER(m_dialog) {
                        draw_dialog(right_box, m_font, "SCALE");
                    }
                }
            }

        private:
            static constexpr neutrino::rect left_box{30, 80, 280, 200};
            static constexpr neutrino::rect right_box{330, 80, 280, 200};

            // The clip way: only a band in the middle of the dialog is drawn, `open` of its height.
            void draw_dialog_clipped(neutrino::rect r, float open) {
                const int h = static_cast <int>(std::lround(static_cast <float>(r.h) * open));
                if (h <= 0) {
                    return;
                }
                neutrino::painter_state s = neutrino::get_painter_state();
                s.clip = neutrino::rect{r.x, r.y + (r.h - h) / 2, r.w, h};
                WITH_STATE(s) {
                    draw_dialog(r, m_font, "CLIP");
                }
            }

            void draw_backdrop() {
                for (int y = 0; y < screen_h; y += 20) {
                    for (int x = 0; x < screen_w; x += 20) {
                        const bool dark = ((x + y) / 20) % 2 == 0;
                        neutrino::draw_rect_fill(neutrino::rect{x, y, 20, 20},
                                                 dark ? neutrino::color{50, 80, 60} : neutrino::color{60, 96, 70});
                    }
                }
            }

            // Declared squashed flat: a frame drawn before the first fixed_update() shows it closed.
            neutrino::layer_id m_dialog = declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                                         .style = {.scale = neutrino::layer_scale{1.0f, 0.0f}}});
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_open = 0.0f;     // 0 closed, 1 open
            float m_wanted = 0.0f;
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 23,
        .title = "Open a dialog from its middle",
        .summary = "Opening in 200 ms: the clip and a layer's scale",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <dialog_open_scene>();
        }}};
}
