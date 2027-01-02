//
// How-to > Effects, recipe 58: Fly through a starfield
//
// Stars rush toward the viewer out of the middle of the screen, dim far away and bright close
// by. Each star has a place in 3-D and comes nearer every step; a perspective division, x / z
// and y / z, puts it on the screen, so the stars spread from the centre as they near, and move
// faster. Each is drawn as a streak from where it was a moment ago to where it is now.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/random.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <array>
#include <cstdint>
#include <memory>

namespace {
    using namespace effects;

    class starfield_scene final : public neutrino::base_scene {
        public:
            starfield_scene() {
                for (star& s : m_stars) {
                    s = new_star(m_dice.between(0.05f, 1.0f));
                }
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();   // back to the cards
                    return;
                }
                for (star& s : m_stars) {
                    s.z -= speed * dt.count();
                    if (s.z < near_z) {
                        s = new_star(1.0f);   // passed us: a new one, far away
                    }
                }
            }

            void render() override {
                neutrino::draw_rect_fill(screen, neutrino::colors::black);
                for (const star& s : m_stars) {
                    const neutrino::render_pos now = project(s.x, s.y, s.z);
                    const neutrino::render_pos before = project(s.x, s.y, s.z + streak);
                    // Brighter as it comes nearer.
                    const auto b = static_cast <std::uint8_t>(255.0f * (1.0f - s.z));
                    neutrino::draw_line(before, now, neutrino::color{b, b, b});
                }
            }

        private:
            struct star {
                float x;
                float y;
                float z;   // 1 far .. near_z close
            };

            static constexpr float speed = 0.35f;     // depth units a second
            static constexpr float near_z = 0.05f;
            static constexpr float streak = 0.02f;    // how much depth a streak shows

            star new_star(float z) {
                return {m_dice.between(-1.0f, 1.0f), m_dice.between(-1.0f, 1.0f), z};
            }

            // Perspective: x / z, so near stars spread from the centre and move faster.
            [[nodiscard]] static neutrino::render_pos project(float x, float y, float z) {
                return {screen_w / 2.0f + 160.0f * x / z, screen_h / 2.0f + 160.0f * y / z};
            }

            neutrino::random_generator m_dice{3};
            std::array <star, 400> m_stars{};
    };

    const tutorials::registration card{{
        .part = 58,
        .title = "Fly through a starfield",
        .summary = "Stars rushing out of the screen, in 3-D",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <starfield_scene>(); }}};
}
