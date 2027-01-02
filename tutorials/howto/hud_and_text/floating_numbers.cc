//
// How-to > HUD and text, recipe 14: Pop up damage numbers in the world
//
// A ghost, a pumpkin and a berry on grass, seen through a camera three times zoomed. Each hit
// shows its damage as a number that jumps out of the creature, rises and fades; a critical hit
// is yellow and twice as large. The numbers are drawn on a HUD layer where the camera shows
// the world point they rose from, so they follow the camera without growing with its zoom. A
// timer stands in for the game: the camera drifts, and a hit lands every 0.3 s.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include "creatures.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace {
    using namespace hud_and_text;

    // A number that rises from where something was hit, and fades.
    struct popup {
        neutrino::world_pos at;
        std::string text;
        neutrino::color colour;
        float scale;
        float age = 0.0f;   // seconds
    };

    constexpr float popup_life = 1.0f;   // seconds

    class floating_numbers_scene final : public neutrino::base_scene {
        public:
            void spawn(neutrino::world_pos at, int amount, bool critical) {
                m_popups.push_back({at, std::to_string(amount),
                                    critical ? neutrino::color{255, 220, 60} : neutrino::colors::white,
                                    critical ? 2.0f : 1.0f});
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                for (popup& p : m_popups) {
                    p.age += dt.count();
                }
                std::erase_if(m_popups, [](const popup& p) { return p.age >= popup_life; });

                // The demo: the camera drifts, and a hit lands every 0.3 s.
                m_time += dt.count();
                m_cam.target = neutrino::world_pos{160.0f + 40.0f * std::sin(m_time * 0.7f), 175.0f};
                m_clock += dt.count();
                if (m_clock >= 0.3f) {
                    m_clock -= 0.3f;
                    const std::size_t who = m_hits % m_creatures.size();
                    const neutrino::world_pos head{m_creatures[who].x + static_cast <float>(m_hits % 3) * 3.0f - 3.0f,
                                                   ground_y - 18.0f};
                    spawn(head, 7 + static_cast <int>((m_hits * 37) % 41), m_hits % 4 == 3);
                    ++m_hits;
                }
            }

            void render() override {
                WITH_LAYER(m_world) {
                    neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{120, 170, 220});
                    neutrino::set_camera(m_cam);
                    draw_ground(m_cam);
                    for (std::size_t i = 0; i < m_creatures.size(); ++i) {
                        neutrino::draw_picture(m_creatures[i], m_sheet.address(i));
                    }
                }
                WITH_LAYER(m_hud) {
                    for (const popup& p : m_popups) {
                        draw_popup(p);
                    }
                }
            }

        private:
            void draw_popup(const popup& p) {
                const float t = p.age / popup_life;                              // 0..1
                const float rise = 36.0f * (1.0f - (1.0f - t) * (1.0f - t));     // fast, then slower
                const float fade = std::clamp((1.0f - t) / 0.4f, 0.0f, 1.0f);    // the last 40% fades
                const neutrino::render_pos at = neutrino::to_render_coords(p.at, m_cam);
                const neutrino::point place{static_cast <int>(std::lround(at.x)),
                                            static_cast <int>(std::lround(at.y - rise))};
                const auto alpha = static_cast <std::uint8_t>(255.0f * fade);
                const int shadow = static_cast <int>(p.scale);
                neutrino::draw_text(neutrino::point{place.x + shadow, place.y + shadow}, p.text, m_font,
                                    {.color = neutrino::color{0, 0, 0, alpha}, .align = neutrino::text_align::center,
                                     .scale = p.scale});
                neutrino::color c = p.colour;
                c.a = alpha;
                neutrino::draw_text(place, p.text, m_font,
                                    {.color = c, .align = neutrino::text_align::center, .scale = p.scale});
            }

            neutrino::layer_id m_world = declare_layer();
            neutrino::layer_id m_hud = declare_layer();
            neutrino::atlas m_sheet = load_creatures();
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            neutrino::camera m_cam{.target = neutrino::world_pos{160.0f, 175.0f}, .zoom = 3.0f};
            std::array <neutrino::world_pos, 3> m_creatures{{{110.0f, ground_y},
                                                             {160.0f, ground_y},
                                                             {210.0f, ground_y}}};
            std::vector <popup> m_popups;
            float m_time = 0.0f;
            float m_clock = 0.0f;
            std::size_t m_hits = 0;
    };

    const tutorials::registration card{{
        .part = 14,
        .title = "Pop up damage numbers",
        .summary = "Numbers rise from hits in the world and fade",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <floating_numbers_scene>();
        }}};
}
