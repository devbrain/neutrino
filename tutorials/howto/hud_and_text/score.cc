//
// How-to > HUD and text, recipe 13: Redraw the score only when it changes
//
// A HUD strip with the score and the high score in digit pictures of the sprite sheet, three
// times their size, over yellow dots drifting across a blue world. The world is drawn every
// frame; the HUD is on an on-demand layer, drawn only when the score changes or the layer lost
// its picture. A line at the bottom counts the frames and the HUD's draws. A timer stands in for
// the game: it scores 250 points every 0.6 s.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/program_folder.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/image.hh>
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

namespace {
    using namespace hud_and_text;

    // The digits of the sheet: 0-5 in a row at (0, 144), 6-9 in the row below, 8 x 8 each.
    [[nodiscard]] neutrino::image_atlas digit_pictures() {
        const neutrino::image sheet =
            neutrino::load_image(neutrino::program_folder() / "assets" / "arcade_platformer.png");
        std::array <neutrino::rect, 10> cells;
        for (int d = 0; d < 10; ++d) {
            cells[static_cast <std::size_t>(d)] = neutrino::rect{(d % 6) * 8, 144 + d / 6 * 8, 8, 8};
        }
        return neutrino::build_atlas(neutrino::slice_image(sheet, cells));
    }

    // Nearest, for crisp pixels; digit_pictures() makes the atlas again if the GPU loses it.
    [[nodiscard]] neutrino::atlas load_digits() {
        return neutrino::atlas::create(digit_pictures(), neutrino::atlas_texture_format::automatic,
                                       neutrino::texture_filter::nearest, digit_pictures);
    }

    class score_scene final : public neutrino::base_scene {
        public:
            void add_score(int points) {
                m_score += points;
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
                // The demo: a timer stands in for the game's scoring.
                m_clock += dt.count();
                if (m_clock >= 0.6f) {
                    m_clock -= 0.6f;
                    add_score(250);
                }
            }

            void render() override {
                ++m_frames;
                WITH_LAYER(m_world) {
                    draw_world();
                }
                // The HUD is kept between frames: drawn again only when the score
                // changed, or when the layer lost its picture.
                if (m_score != m_drawn_score || neutrino::needs_redraw(m_hud)) {
                    WITH_LAYER(m_hud) {
                        neutrino::clear();
                        draw_hud();
                    }
                    m_drawn_score = m_score;
                    ++m_hud_draws;
                }
            }

        private:
            void draw_hud() {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, 40}, neutrino::color{12, 12, 20, 220});
                neutrino::draw_text(neutrino::point{16, 12}, "SCORE", m_font);
                draw_number(neutrino::point{72, 8}, m_score, 7, 3.0f);
                neutrino::draw_text(neutrino::point{420, 12}, "HI", m_font);
                draw_number(neutrino::point{448, 8}, std::max(m_score, 25000), 7, 3.0f);
            }

            // `value` in `width` digits, leading zeros included, each digit a picture.
            void draw_number(neutrino::point at, int value, int width, float scale) {
                const int step = static_cast <int>(8.0f * scale);
                for (int i = width - 1; i >= 0; --i) {
                    neutrino::draw_picture(neutrino::point{at.x + i * step, at.y},
                                           m_digits.address(static_cast <std::size_t>(value % 10)), {.scale = scale});
                    value /= 10;
                }
            }

            void draw_world() {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{40, 70, 110});
                for (int i = 0; i < 12; ++i) {
                    const float speed = 30.0f + 7.0f * static_cast <float>(i);   // render units a second
                    const float x = std::fmod(static_cast <float>(i) * 61.0f + m_time * speed,
                                              static_cast <float>(screen_w + 40)) - 20.0f;
                    neutrino::draw_circle_fill(neutrino::render_pos{x, 90.0f + 19.0f * static_cast <float>(i)}, 10.0f,
                                               neutrino::color{240, 200, 90});
                }
                // Drawn every frame, on the world layer: how often each layer was drawn.
                const std::string stats = "frames " + std::to_string(m_frames) + "   HUD drawn " +
                                          std::to_string(m_hud_draws) + " times";
                neutrino::draw_text(neutrino::point{16, screen_h - 24}, stats, m_font);
            }

            neutrino::layer_id m_world = declare_layer();
            neutrino::layer_id m_hud = declare_layer({.redraw = neutrino::redraw_mode::on_demand});
            neutrino::atlas m_digits = load_digits();
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            int m_score = 0;
            int m_drawn_score = 0;
            int m_frames = 0;
            int m_hud_draws = 0;
            float m_time = 0.0f;
            float m_clock = 0.0f;
    };

    const tutorials::registration card{{
        .part = 13,
        .title = "Redraw the score when it changes",
        .summary = "Digit pictures on an on-demand HUD layer",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <score_scene>(); }}};
}
