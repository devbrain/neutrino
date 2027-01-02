//
// How-to > Screens and transitions, recipe 66: Draw pixel art at a low resolution under crisp text
//
// A strip of grass and earth with coins and a small ghost, drawn into a world layer of 320 x 180
// pixels that is stretched over the 640 x 360 screen, so each art pixel is a 2 x 2 block; over
// it, a HUD whose text is drawn at the screen's full resolution.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include "tiles.hh"
#include <tutorials.hh>

#include <cmath>
#include <memory>

namespace {
    using namespace tiles;

    class low_res_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
            }

            void render() override {
                WITH_LAYER(m_world) {
                    // In the world's own pixels: 320 x 180.
                    neutrino::draw_rect_fill(neutrino::rect{0, 0, world_w, world_h}, neutrino::color{90, 160, 230});
                    for (int x = 0; x < world_w; x += 16) {
                        neutrino::draw_picture(neutrino::point{x, 128}, m_tiles.address(grass_tile));
                        neutrino::draw_picture(neutrino::point{x, 144}, m_tiles.address(dirt_tile));
                        neutrino::draw_picture(neutrino::point{x, 160}, m_tiles.address(dirt_tile));
                    }
                    for (int x = 40; x < world_w; x += 60) {
                        neutrino::draw_picture(neutrino::point{x, 96}, m_tiles.address(coin_tile));
                    }
                    const float ghost_x = 20.0f + std::fmod(30.0f * m_time, 280.0f);
                    neutrino::draw_picture(neutrino::render_pos{ghost_x, 112.0f}, m_tiles.address(ghost_tile));
                }
                WITH_LAYER(m_hud) {
                    // In render units: 640 x 360, so a letter's pixel is half a world pixel.
                    neutrino::draw_rect_fill(neutrino::rect{8, 8, 236, 40}, neutrino::color{0, 0, 0, 150});
                    neutrino::draw_text(neutrino::point{16, 12}, "SCORE 001200", m_font);
                    neutrino::draw_text(neutrino::point{16, 28}, "COINS x5   LIVES x3", m_font,
                                        {.color = neutrino::colors::gold});
                }
            }

        private:
            static constexpr int world_w = 320;
            static constexpr int world_h = 180;

            neutrino::layer_id m_world = declare_layer({.size = neutrino::dim{world_w, world_h}});
            neutrino::layer_id m_hud = declare_layer();
            neutrino::atlas m_tiles = load_tiles();
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 66,
        .title = "Low-res pixel art, crisp text",
        .summary = "A 320 x 180 world under a 640 x 360 HUD",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <low_res_scene>(); }}};
}
