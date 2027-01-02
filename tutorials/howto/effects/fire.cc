//
// How-to > Effects, recipe 57: Burn a fire on the CPU
//
// The demo-scene fire behind the words PRESS FIRE. The fire's heat is an indexed canvas of
// 160 x 90 cells, a palette entry each: every step the bottom row gets new random heat, and
// every other cell becomes the average of the cells below it, a little cooler, so the heat
// rises, spreads and dies away. The palette turns heat into colour. The canvas is presented
// into a target texture of its own size, filtered linearly, which is drawn stretched over the
// screen: a smooth fire.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/random.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/canvas.hh>
#include <neutrino/video/image/palette_builder.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>
#include <neutrino/video/texture.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>

namespace {
    using namespace effects;

    // Heat 0-255 as colour: black, then red, yellow and white as it gets hotter.
    [[nodiscard]] neutrino::palette fire_palette() {
        neutrino::palette_builder b(256);
        b.ramp({{0, neutrino::colors::black}, {102, neutrino::colors::red}, {204, neutrino::colors::yellow},
                {255, neutrino::colors::white}});
        return std::move(b).build();
    }

    class fire_scene final : public neutrino::base_scene {
        public:
            fire_scene() {
                if (m_smooth) {
                    m_smooth->set_filter(neutrino::texture_filter::linear);
                    m_smooth->on_lost([](neutrino::texture&) {});   // drawn again every frame
                }
            }

            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();   // back to the cards
                    return;
                }
                WITH_PIXELS(m_fire, heat) {   // a cell's palette entry is its heat
                    // New heat along the bottom row...
                    for (std::uint8_t& h : heat.row(fire_h - 1)) {
                        h = m_dice.chance(0.5f) ? 255 : 0;
                    }
                    // ...rises: each cell is the average of the cells below it, a little cooler.
                    for (int y = 0; y < fire_h - 1; ++y) {
                        const std::span <std::uint8_t> row = heat.row(y);
                        const std::span <const std::uint8_t> below = heat.row(y + 1);
                        const std::span <const std::uint8_t> two_below = heat.row(std::min(y + 2, fire_h - 1));
                        for (std::size_t x = 0; x < row.size(); ++x) {
                            const std::size_t left = x > 0 ? x - 1 : x;
                            const std::size_t right = x + 1 < row.size() ? x + 1 : x;
                            const int sum = below[left] + below[x] + below[right] + two_below[x];
                            row[x] = static_cast <std::uint8_t>(std::max(0, sum - 6) / 4);
                        }
                    }
                }
            }

            void render() override {
                if (!m_smooth) {
                    return;   // no texture: the driver refused it
                }
                WITH_TARGET(*m_smooth) {
                    m_fire.present();   // a texture pixel per cell
                }
                // Stretched over the screen, smoothly; the raw bottom rows left out.
                neutrino::draw_texture(*m_smooth, screen, {.src = neutrino::rect{0, 0, fire_w, fire_h - 3}});
                neutrino::draw_text(neutrino::point{screen_w / 2, 120}, "PRESS FIRE", m_font,
                                    {.color = neutrino::colors::white, .align = neutrino::text_align::center,
                                     .scale = 4.0f});
            }

        private:
            static constexpr int fire_w = 160;
            static constexpr int fire_h = 90;

            neutrino::indexed_canvas m_fire =
                neutrino::indexed_canvas::create(neutrino::dim{fire_w, fire_h}, fire_palette());   // all cold
            std::optional <neutrino::texture> m_smooth =
                neutrino::texture::create(neutrino::dim{fire_w, fire_h}, neutrino::texture_access::target);
            neutrino::random_generator m_dice{1};
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
    };

    const tutorials::registration card{{
        .part = 57,
        .title = "Burn a fire on the CPU",
        .summary = "The demo-scene fire, on an indexed canvas",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <fire_scene>(); }}};
}
