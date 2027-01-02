//
// How-to > HUD and text, recipe 11: Draw a health bar that drains
//
// A boss bar over a purple egg, and a player bar: each is a dark tray, a light trail and the
// health. A hit flashes the bar white, and the trail holds where the health was for a moment,
// then slides down to it. Below them, pips for lives and for ammo, the round being reloaded
// filling from the bottom. A timer stands in for the game: it hits the boss and the player,
// fires the gun and reloads it, and fills a bar that has run out.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include "screen.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>

namespace {
    using namespace hud_and_text;

    // A bar of 0..1. `trail` is the lighter bar behind the health: it holds where the
    // health was for a moment after a hit, then slides down to it.
    struct energy_bar {
        float health = 1.0f;
        float trail = 1.0f;
        float hold = 0.0f;   // seconds before the trail starts to slide
        float flash = 0.0f;  // 1 at a hit, fading to 0

        void hit(float amount) {
            health = std::max(0.0f, health - amount);
            hold = 0.4f;
            flash = 1.0f;
        }

        void advance(float dt) {
            flash = std::max(0.0f, flash - 5.0f * dt);
            if (hold > 0.0f) {
                hold -= dt;
            } else {
                trail = std::max(health, trail - 0.5f * dt);   // half the bar a second
            }
        }
    };

    void draw_energy_bar(neutrino::render_rect r, const energy_bar& b, neutrino::color fill) {
        const neutrino::render_rect in{r.x + 2, r.y + 2, r.w - 4, r.h - 4};
        neutrino::draw_rect_fill(r, neutrino::color{16, 14, 22});                        // the tray
        neutrino::draw_rect_fill(neutrino::render_rect{in.x, in.y, in.w * b.trail, in.h},
                                 neutrino::color{250, 214, 140});                          // just lost
        neutrino::draw_rect_fill(neutrino::render_rect{in.x, in.y, in.w * b.health, in.h},
                                 fill.mix(neutrino::colors::white, b.flash));              // what is left
        neutrino::draw_rect_fill(neutrino::render_rect{in.x, in.y, in.w * b.health, 2.0f},
                                 neutrino::color{255, 255, 255, 70});                      // a lit top edge
        neutrino::draw_rect(r, neutrino::color{230, 230, 240});
    }

    // `count` pips in a row, the first `full` lit; `next` (0..1) fills the pip after them.
    void draw_pips(neutrino::point at, neutrino::dim pip, int gap, int count, int full, float next,
                   neutrino::color on) {
        for (int i = 0; i < count; ++i) {
            const neutrino::rect r{at.x + i * (pip.width + gap), at.y, pip.width, pip.height};
            neutrino::draw_rect_fill(r, neutrino::color{16, 14, 22});
            if (i < full) {
                neutrino::draw_rect_fill(r, on);
            } else if (i == full && next > 0.0f) {
                const int h = static_cast <int>(static_cast <float>(r.h) * next);
                neutrino::draw_rect_fill(neutrino::rect{r.x, r.y + r.h - h, r.w, h}, on * 0.6f);
            }
            neutrino::draw_rect(r, i < full ? on * 1.4f : on * 0.5f);
        }
    }

    class health_bar_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                const float s = dt.count();
                m_boss.advance(s);
                m_player.advance(s);

                // The demo: a timer stands in for the game's hits and shots.
                m_clock += s;
                if (m_clock >= 0.9f) {
                    m_clock -= 0.9f;
                    static constexpr std::array <float, 5> hits{0.12f, 0.05f, 0.16f, 0.08f, 0.1f};
                    m_boss.hit(hits[m_hits % hits.size()]);
                    if (m_hits % 2 == 1) {
                        m_player.hit(0.07f);
                    }
                    ++m_hits;
                }
                fire_and_reload(s);
                // A bar whose trail has run out fills up again, so the demo goes on.
                if (m_boss.trail <= 0.0f) {
                    m_boss = energy_bar{};
                }
                if (m_player.trail <= 0.0f) {
                    m_player = energy_bar{};
                }
            }

            void render() override {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{44, 52, 78});
                draw_boss();
                neutrino::draw_text(neutrino::point{40, 28}, "KRYPTON BOSS", m_font,
                                    {.color = neutrino::color{250, 214, 140}});
                draw_energy_bar(neutrino::render_rect{40.0f, 48.0f, 560.0f, 18.0f}, m_boss,
                                neutrino::color{214, 40, 52});

                neutrino::draw_text(neutrino::point{40, 268}, "HEALTH", m_font);
                draw_energy_bar(neutrino::render_rect{40.0f, 288.0f, 200.0f, 14.0f}, m_player,
                                neutrino::color{60, 200, 110});
                neutrino::draw_text(neutrino::point{280, 268}, "LIVES", m_font);
                draw_pips(neutrino::point{280, 288}, neutrino::dim{14, 14}, 4, 5, m_lives, 0.0f,
                          neutrino::color{240, 90, 110});
                neutrino::draw_text(neutrino::point{420, 268}, "AMMO", m_font);
                draw_pips(neutrino::point{420, 284}, neutrino::dim{6, 22}, 3, clip, m_ammo, m_reload,
                          neutrino::color{250, 200, 70});
            }

        private:
            static constexpr int clip = 12;   // the rounds the gun holds

            // The demo's boss: an egg with a shine.
            void draw_boss() {
                neutrino::fill_polygon(neutrino::ellipse(neutrino::render_pos{320.0f, 165.0f}, 52.0f, 66.0f),
                                       neutrino::color{190, 150, 220});
                neutrino::fill_polygon(neutrino::ellipse(neutrino::render_pos{300.0f, 140.0f}, 14.0f, 20.0f),
                                       neutrino::color{255, 255, 255, 90});
            }

            // The demo's gun: a shot every 0.15 s until the clip is empty, then a round loaded
            // every 0.4 s until it is full.
            void fire_and_reload(float s) {
                if (m_reloading) {
                    m_reload += s / 0.4f;
                    if (m_reload >= 1.0f) {
                        m_reload = 0.0f;
                        ++m_ammo;
                        m_reloading = m_ammo < clip;
                    }
                    return;
                }
                m_gun += s;
                if (m_gun >= 0.15f) {
                    m_gun -= 0.15f;
                    --m_ammo;
                    m_reloading = m_ammo == 0;
                }
            }

            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            energy_bar m_boss;
            energy_bar m_player;
            int m_lives = 3;
            int m_ammo = clip;
            float m_reload = 0.0f;       // 0..1 of the round being loaded
            bool m_reloading = false;
            float m_gun = 0.0f;          // seconds since the last shot
            float m_clock = 0.0f;        // seconds since the last hit
            std::size_t m_hits = 0;
    };

    const tutorials::registration card{{
        .part = 11,
        .title = "Draw a health bar that drains",
        .summary = "A lagging damage trail, pips for lives and ammo",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <health_bar_scene>();
        }}};
}
