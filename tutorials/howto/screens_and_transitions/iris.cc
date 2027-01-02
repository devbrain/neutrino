//
// How-to > Screens and transitions, recipe 64: Write a transition of your own: an iris
//
// Two title cards, LEVEL 1 and LEVEL 2, each with the hero, a yellow ball. I changes one into the
// other through an iris: the old card closes in a shrinking circle on the hero, the screen goes
// black, and the new card opens out of a circle at the same place. O changes them through an
// iris out: the old card shrinks away into a circle round the hero, and the new one shows
// outside it.
//
// Controls: I the iris, O the iris out; Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/scene/transition.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace {
    using namespace stage;

    // The hero's place on the screen: each iris closes on it and opens from it.
    constexpr neutrino::render_pos hero{420.0f, 220.0f};

    // Covers everything outside the circle at @p centre of @p radius, out to @p reach.
    void draw_outside_circle(neutrino::render_pos centre, float radius, float reach, neutrino::color c) {
        constexpr int sides = 64;
        std::vector <neutrino::vertex> ring;
        ring.reserve(6 * sides);
        for (int i = 0; i < sides; ++i) {
            const float a0 = 6.2831853f * static_cast <float>(i) / sides;
            const float a1 = 6.2831853f * static_cast <float>(i + 1) / sides;
            const auto at = [&](float r, float a) {
                return neutrino::vertex{.position = {centre.x + r * std::cos(a), centre.y + r * std::sin(a)},
                                        .color = c};
            };
            ring.insert(ring.end(), {at(radius, a0), at(reach, a0), at(reach, a1),
                                     at(radius, a0), at(reach, a1), at(radius, a1)});
        }
        neutrino::draw_geometry(ring);
    }

    // Closes on the old picture to a point at `centre`, then opens on the new scene.
    class iris {
        public:
            explicit iris(neutrino::render_pos centre, neutrino::sim_duration duration = neutrino::sim_duration{1.2f})
                : m_centre(centre), m_duration(duration) {
            }

            void update(neutrino::sim_duration dt) {
                m_time += dt;
            }

            void draw(const neutrino::transition_frame& f) const {
                const neutrino::render_rect area = f.area();
                // Far enough to cover the corners from anywhere in the area, round the 64 sides.
                const float reach = 1.1f * std::hypot(area.w, area.h);
                const float p = std::min(1.0f, m_time / m_duration);        // 0..1
                const float closed = std::abs(2.0f * p - 1.0f);             // 1 open, 0 shut, 1 open
                const float radius = reach * closed * closed;
                if (p < 0.5f) {
                    f.draw_old(area, area);                                  // the old picture, whole
                }
                draw_outside_circle(m_centre, radius, reach, neutrino::colors::black);
            }

            [[nodiscard]] bool finished() const {
                return m_time >= m_duration;
            }

        private:
            neutrino::render_pos m_centre;
            neutrino::sim_duration m_duration;
            neutrino::sim_duration m_time{0.0f};
    };

    // The old picture inside the circle at @p centre of @p radius; the new scene shows outside it.
    void draw_old_in_circle(const neutrino::transition_frame& f, neutrino::render_pos centre, float radius) {
        constexpr int sides = 64;
        const neutrino::render_rect area = f.area();
        // A point of the render area, and where it is in the old picture: 0..1 across the area.
        const auto at = [&](float x, float y) {
            return neutrino::vertex{.position = {x, y},
                                    .uv = {(x - area.x) / area.w, (y - area.y) / area.h}};
        };
        std::vector <neutrino::vertex> fan;
        fan.reserve(3 * sides);
        for (int i = 0; i < sides; ++i) {
            const float a0 = 6.2831853f * static_cast <float>(i) / sides;
            const float a1 = 6.2831853f * static_cast <float>(i + 1) / sides;
            fan.insert(fan.end(), {at(centre.x, centre.y),
                                   at(centre.x + radius * std::cos(a0), centre.y + radius * std::sin(a0)),
                                   at(centre.x + radius * std::cos(a1), centre.y + radius * std::sin(a1))});
        }
        neutrino::draw_geometry(fan, f.old_picture());
    }

    // Shrinks the old picture away into a circle round `centre`, the new scene showing outside it.
    class iris_out {
        public:
            explicit iris_out(neutrino::render_pos centre,
                              neutrino::sim_duration duration = neutrino::sim_duration{1.2f})
                : m_centre(centre), m_duration(duration) {
            }

            void update(neutrino::sim_duration dt) {
                m_time += dt;
            }

            void draw(const neutrino::transition_frame& f) const {
                const neutrino::render_rect area = f.area();
                const float left = 1.0f - std::min(1.0f, m_time / m_duration);   // 1..0
                draw_old_in_circle(f, m_centre, std::hypot(area.w, area.h) * left * left);
            }

            [[nodiscard]] bool finished() const {
                return m_time >= m_duration;
            }

        private:
            neutrino::render_pos m_centre;
            neutrino::sim_duration m_duration;
            neutrino::sim_duration m_time{0.0f};
    };

    // A level's title card: its name over stripes of its colour, and the hero.
    class card_scene final : public neutrino::base_scene {
        public:
            card_scene(int level, neutrino::color background)
                : m_level(level), m_background(background) {
            }

            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                // I: the iris, closing on the hero and opening on the other level's card.
                if (in.pressed(neutrino::key::i)) {
                    neutrino::replace_scene(other_level(), iris{hero});
                }
                // O: this card shrinking away into a circle round the hero.
                if (in.pressed(neutrino::key::o)) {
                    neutrino::replace_scene(other_level(), iris_out{hero});
                }
            }

            void render() override {
                neutrino::draw_rect_fill(screen, m_background);
                for (int x = 0; x < screen_w; x += 40) {
                    neutrino::draw_line(neutrino::point{x, 0}, neutrino::point{x, screen_h - 1},
                                        m_background.adjust_brightness(1.3f));
                }
                neutrino::draw_text(neutrino::point{screen_w / 2, 80}, "LEVEL " + std::to_string(m_level), m_font,
                                    {.align = neutrino::text_align::center, .scale = 4.0f});
                neutrino::draw_circle_fill(hero, 24.0f, neutrino::colors::gold);
            }

        private:
            // Level 1's card leads to level 2's, and level 2's back to level 1's.
            [[nodiscard]] std::unique_ptr <card_scene> other_level() const {
                if (m_level == 1) {
                    return std::make_unique <card_scene>(2, neutrino::color{40, 90, 60});
                }
                return std::make_unique <card_scene>(1, neutrino::color{50, 60, 120});
            }

            int m_level;
            neutrino::color m_background;
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
    };

    const tutorials::registration card{{
        .part = 64,
        .title = "Write an iris transition",
        .summary = "I closes on the hero, O shrinks it in a circle",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <card_scene>(1, neutrino::color{50, 60, 120});
        }}};
}
