//
// How-to > Effects, recipe 56: Draw a laser beam that pulses
//
// Two laser beams cross a dark room between two posts, each a hot core inside a soft glow
// whose brightness throbs. A beam is one wide line: its width gradient goes from transparent at
// both edges to near-white at the core, and a triangle wave scales the glow's alpha. Drawn with
// the add blend, the beams light the room behind them.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <cmath>
#include <cstdint>
#include <memory>

namespace {
    using namespace effects;

    // 0 at the start of each period, 1 in its middle, 0 at its end.
    [[nodiscard]] float triangle_wave(float t, float period) {
        const float phase = std::fmod(t / period, 1.0f);
        return 1.0f - std::abs(2.0f * phase - 1.0f);
    }

    class laser_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();   // back to the cards
                    return;
                }
                m_time += dt.count();
            }

            void render() override {
                WITH_LAYER(m_world) {
                    neutrino::draw_rect_fill(screen, neutrino::color{16, 18, 30});
                    neutrino::draw_rect_fill(neutrino::rect{40, 80, 24, 200}, neutrino::colors::dim_gray);
                    neutrino::draw_rect_fill(neutrino::rect{576, 80, 24, 200}, neutrino::colors::dim_gray);
                    const float pulse = 0.5f + 0.5f * triangle_wave(m_time, 0.4f);
                    WITH_STATE() {
                        neutrino::set_draw_blend_mode(neutrino::blend_mode::add);
                        draw_beam(neutrino::point{64, 120}, neutrino::point{575, 120}, neutrino::colors::red, pulse);
                        draw_beam(neutrino::point{64, 240}, neutrino::point{575, 180}, neutrino::colors::deep_sky_blue,
                                  0.5f + 0.5f * triangle_wave(m_time + 0.2f, 0.4f));
                    }
                }
            }

        private:
            // A beam: a hot core with a glow either side whose brightness pulses.
            static void draw_beam(neutrino::point from, neutrino::point to, neutrino::color glow, float pulse) {
                const auto faded = [&](float alpha) {
                    return neutrino::color{glow.r, glow.g, glow.b, static_cast <std::uint8_t>(alpha * pulse)};
                };
                const neutrino::line_params beam{
                    .width = 15.0f,
                    .width_gradient = {faded(0), faded(50), faded(120), faded(220), neutrino::color{255, 240, 240},
                                       faded(220), faded(120), faded(50), faded(0)},
                    .ends = neutrino::line_end::round};
                neutrino::draw_line(from, to, beam);
            }

            neutrino::layer_id m_world = declare_layer();
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 56,
        .title = "Draw a laser beam that pulses",
        .summary = "Two beams with a hot core and a throbbing glow",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <laser_scene>(); }}};
}
