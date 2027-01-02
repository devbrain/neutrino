//
// How-to > Effects, recipe 55: Throw sparks that glow
//
// Bursts of sparks fly, fall and fade over a dark ground: a click throws one where the pointer
// is, and the demo throws one of its own every 0.8 seconds. Each spark is a short streak whose
// colour goes from white-hot to orange to ember red as it ages; drawn with the add blend, the
// sparks add their light where they cross, so a young burst's heart burns white.
//
// Controls: a click throws a burst, Escape goes back to the cards.
//

#include <neutrino/random.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace {
    using namespace effects;

    class sparks_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();   // back to the cards
                    return;
                }
                const float seconds = dt.count();
                if (in.pressed(neutrino::mouse_button::left) && in.pointer().on_screen) {
                    burst(in.pointer().render);
                }
                // The demo: a burst of its own every demo_every, somewhere in the sky.
                m_demo_time += seconds;
                if (m_demo_time >= demo_every) {
                    m_demo_time -= demo_every;
                    burst(neutrino::render_pos{m_dice.between(120.0f, 520.0f), m_dice.between(80.0f, 180.0f)});
                }
                for (spark& s : m_sparks) {
                    s.pos.x += s.vx * seconds;
                    s.pos.y += s.vy * seconds;
                    s.vy += 300.0f * seconds;          // gravity
                    s.vx *= 1.0f - 1.5f * seconds;     // air drag
                    s.age += seconds;
                }
                std::erase_if(m_sparks, [](const spark& s) { return s.age >= s.life; });
            }

            void render() override {
                WITH_LAYER(m_world) {
                    neutrino::draw_rect_fill(screen, neutrino::color{30, 30, 46});
                    neutrino::draw_rect_fill(neutrino::rect{0, 300, screen_w, 60}, neutrino::color{50, 50, 70});
                    WITH_STATE() {
                        neutrino::set_draw_blend_mode(neutrino::blend_mode::add);   // overlaps glow
                        for (const spark& s : m_sparks) {
                            draw_spark(s);
                        }
                    }
                }
            }

        private:
            struct spark {
                neutrino::render_pos pos;
                float vx;
                float vy;
                float age;
                float life;
            };

            static constexpr float demo_every = 0.8f;   // seconds

            void burst(neutrino::render_pos at) {
                for (int i = 0; i < 150; ++i) {
                    const float angle = m_dice.between(0.0f, 6.2831853f);
                    const float speed = m_dice.between(40.0f, 320.0f);
                    m_sparks.push_back({at, speed * std::cos(angle), speed * std::sin(angle) - 80.0f,
                                        0.0f, m_dice.between(0.4f, 1.2f)});
                }
            }

            // A streak along the spark's way, white-hot when young, red when old.
            static void draw_spark(const spark& s) {
                const float t = s.age / s.life;                          // 0 new .. 1 gone
                const neutrino::color hot = t < 0.3f
                                                ? hot_white.mix(orange, t / 0.3f)
                                                : orange.mix(ember, (t - 0.3f) / 0.7f);
                const neutrino::color c{hot.r, hot.g, hot.b, static_cast <std::uint8_t>(255.0f * (1.0f - t))};
                const neutrino::render_pos tail{s.pos.x - s.vx * 0.04f, s.pos.y - s.vy * 0.04f};
                neutrino::draw_line(tail, s.pos, c);
            }

            static constexpr neutrino::color hot_white{255, 250, 220};
            static constexpr neutrino::color orange{255, 150, 40};
            static constexpr neutrino::color ember{140, 20, 0};

            neutrino::layer_id m_world = declare_layer();
            std::vector <spark> m_sparks;
            neutrino::random_generator m_dice{7};
            float m_demo_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 55,
        .title = "Throw sparks that glow",
        .summary = "Bursts of sparks, added; a click throws one",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <sparks_scene>(); }}};
}
