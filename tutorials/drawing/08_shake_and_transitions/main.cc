//
// Neutrino Drawing Tutorial 08: Shake and Transitions
//
// A hit that shakes the picture and flashes it red, an old TV switching off, and a spin
// about the boat. All three move the layers; none draws them differently.
//
// Controls: 1 hit, 2 TV off, 3 spin, Escape quits.
//
// ==========================================================================================
// THEORY: MOVING A PICTURE AS A WHOLE
// ==========================================================================================
//
// A layer is combined as one textured rectangle, a quad, and a quad can be placed with a 2D
// transform: moved, scaled, turned. A point p of the layer, with a pivot c, a scale (sx, sy),
// an angle r and an offset o, lands at
//
//     p' = c + R(r) * S(sx, sy) * (p - c) + o
//
// The pivot is the point that stays where it is: scaled about the centre, the picture
// shrinks toward the centre; turned about the boat, the world goes round the boat. None of
// it touches the layer's pixels, so it costs the same whatever the layer holds.
//
// Screen shake. Each step the picture is moved by a random offset, within a reach that
// shrinks to 0 over the hit's 0.45 s: violent at first, then settling. Smoother shakes use
// noise instead of independent random jumps, and some scale the reach with the square of a
// "trauma" value that hits add to; the idea is the same.
//
// Flash. A tint multiplies the colour channel by channel. White (255, 255, 255) changes
// nothing; (255, 70, 70) keeps red and cuts green and blue to about a quarter, so the
// picture turns red. The tint goes from red back to white over the first 0.18 s of the hit.
//
// Easing. A transition runs a progress p from 0 to 1, holds it, and runs it back. p follows
// smoothstep of the time, p = 3t^2 - 2t^3, so it starts and ends gently.
//
// TV off. An old CRT switching off: the picture collapses to a bright line, then the line to
// a dot. Over the first 60% of p the vertical scale goes from 1 to 0.006 (a line about two
// units high stays), over the last 40% the horizontal scale from 1 to 0, both about the
// centre of the screen:
//
//        p = 0               p = 0.6             p = 1
//   +--------------+
//   |              |
//   |   picture    |     ==============            .
//   |              |
//   +--------------+
//
// Spin. The scale goes from 1 to 0 and the angle from 0 to 540 degrees, a turn and a half,
// about the boat's sail: the picture whirls away into the boat, and back out.
//
// ==========================================================================================
// HOW THIS SCENE IS BUILT
// ==========================================================================================
//
//   3  m_keys     on demand            the key bar: never moved
//   2  m_world    every frame, 320x180 the boat
//   1  m_scenery  on demand            sky, lake, mountains, hills
//
// fixed_update() moves the hit and the transition on, works out this step's offset, tint,
// scale, angle and pivot, and writes them into the styles of m_scenery and m_world. It draws
// nothing. render() draws the scenery once and the boat every frame, both unmoved. The
// default compositor then combines each layer with the style it finds.
//
// ==========================================================================================
// IN NEUTRINO
// ==========================================================================================
//
// style_of(id) returns the layer's style, a layer_style, by reference. Change it at any
// time, in fixed_update() or render(); the compositor reads it after render(). The fields
// used here (<neutrino/video/painter/layer_style.hh>):
//
//   offset            moves the layer, in render units, after scaling and turning
//   tint              multiplies its colour; white changes nothing
//   scale             per axis, layer_scale{sx, sy}; a single float scales both. Finite and
//                     not negative: 0 hides the layer; mirroring is done by flip, not by -1
//   rotation_degrees  clockwise, about the pivot
//   pivot             the point scale and rotation are about, in render units from the
//                     top-left of the rectangle the layer is drawn onto. Unset: that
//                     rectangle's centre
//
// How the engine places a layer. It finds the rectangle the layer is drawn onto: here the
// whole screen, since a layer that mirrors the picture lands on its own pixels and a layer
// with a size of its own is stretched over the render area. It scales that rectangle about
// the pivot, moves it by the offset, and hands it to the GPU with the angle and the pivot,
// and with the flip, which mirrors the picture inside its rectangle.
//
// Moving several layers as one. The scenery and the world get the same style. Both are
// drawn onto the same rectangle, the screen, so the same pivot is the same point for both,
// and they shrink and turn together. That the world has 320x180 pixels of its own makes no
// difference: the pivot is measured in render units on the rectangle it is drawn onto. A
// compositor that draws pieces of layers onto different rectangles must give each piece its
// own pivot; tutorial 12 shows how.
//
// What is left uncovered. Where the shrunken or turned layers no longer cover the screen,
// nothing is drawn: the scene's picture is transparent there, and the window shows black.
//
// The key bar is a layer whose style never changes, so it neither shakes nor turns. A HUD
// that must stay readable during a hit goes on a layer of its own for this reason.
//
// Timing. The offset is chosen in fixed_update(), which runs at a fixed rate, so the shake
// is the same however fast the screen refreshes. The random numbers come from a generator
// with a fixed seed, so a run shakes the same way every time.
//
// ==========================================================================================
// TRY
// ==========================================================================================
//
// - Spin about {0, 0}: the picture turns about the screen's top-left corner.
// - Include m_keys in the loop that sets the styles: the key bar shakes and spins too.
// - Collapse the TV to a vertical scale of 0 instead of 0.006: the line never shows.
//

#include <neutrino/application.hh>
#include <neutrino/entry_point.hh>
#include <neutrino/input/action.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/video/painter.hh>

#include <night_lake.hh>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <random>

namespace {
    using namespace night_lake;

    class shake_scene final : public neutrino::base_scene {
        public:
            shake_scene()
                : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_world(declare_layer({.size = neutrino::dim{world_w, world_h}})),
                  m_keys(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                const float seconds = dt.count();
                m_time += seconds;
                if (in.pressed(neutrino::key::num_1)) {
                    m_hit = hit_time;
                }
                if (m_transition < 0.0f && in.pressed(neutrino::key::num_2)) {
                    m_transition = 0.0f;
                    m_spin = false;
                }
                if (m_transition < 0.0f && in.pressed(neutrino::key::num_3)) {
                    m_transition = 0.0f;
                    m_spin = true;
                }
                m_hit = std::max(0.0f, m_hit - seconds);
                if (m_transition >= 0.0f) {
                    m_transition += seconds;
                    if (m_transition >= transition_time) {
                        m_transition = -1.0f;
                    }
                }

                // The hit: the picture jumps about, less and less, and is red at first.
                const float reach = 7.0f * m_hit / hit_time;
                std::uniform_real_distribution <float> jump(-reach, reach);
                const neutrino::point offset{static_cast <int>(std::lround(jump(m_rng))),
                                             static_cast <int>(std::lround(jump(m_rng)))};
                const float red = smooth((m_hit - (hit_time - flash_time)) / flash_time);
                const color tint = neutrino::colors::white.mix(hit_red, red);

                // The transition: out, a pause, back in.
                const float p = transition_progress();
                neutrino::layer_scale scale{};
                float rotation = 0.0f;
                std::optional <neutrino::point> pivot;     // unset: the centre of the screen
                if (m_spin) {
                    scale = neutrino::layer_scale{1.0f - p};
                    rotation = 540.0f * p;
                    pivot = neutrino::point{screen_w / 2, 2 * (waterline - 12)}; // the boat's sail
                } else {
                    // A line first, the height going to almost nothing; then a dot.
                    const float collapse = std::min(p / 0.6f, 1.0f);
                    const float shrink = std::clamp((p - 0.6f) / 0.4f, 0.0f, 1.0f);
                    scale = neutrino::layer_scale{1.0f - shrink, 1.0f - 0.994f * collapse};
                }

                // The same move for the scenery and the world. A pivot is measured from the
                // rectangle the layer is drawn onto: here the whole screen for both, the
                // world's 320x180 pixels being stretched over it.
                for (const neutrino::layer_id id : {m_scenery, m_world}) {
                    neutrino::layer_style& style = style_of(id);
                    style.offset = offset;
                    style.tint = tint;
                    style.scale = scale;
                    style.rotation_degrees = rotation;
                    style.pivot = pivot;
                }
            }

            void render() override {
                if (neutrino::needs_redraw(m_scenery)) {
                    WITH_LAYER(m_scenery) {
                        draw_scenery();
                    }
                }
                if (neutrino::needs_redraw(m_keys)) {
                    WITH_LAYER(m_keys) {
                        draw_key_bar(m_font, "1 HIT   2 TV OFF   3 SPIN   ESC QUIT");
                    }
                }
                WITH_LAYER(m_world) {
                    draw_boat(world_w / 2, waterline + bob(m_time), 1);
                }
            }

        private:
            static constexpr float hit_time = 0.45f;
            static constexpr float flash_time = 0.18f;
            static constexpr float transition_out = 0.7f;
            static constexpr float transition_hold = 0.25f;
            static constexpr float transition_in = 0.7f;
            static constexpr float transition_time = transition_out + transition_hold + transition_in;

            // 0 when there is no transition; during one, 0 → 1, a pause at 1, then 1 → 0.
            [[nodiscard]] float transition_progress() const {
                if (m_transition < 0.0f) {
                    return 0.0f;
                }
                if (m_transition < transition_out) {
                    return smooth(m_transition / transition_out);
                }
                if (m_transition < transition_out + transition_hold) {
                    return 1.0f;
                }
                return 1.0f - smooth((m_transition - transition_out - transition_hold) / transition_in);
            }

            neutrino::layer_id m_scenery;
            neutrino::layer_id m_world;
            neutrino::layer_id m_keys;
            bios_text m_font;

            std::mt19937 m_rng{42};
            float m_time{0.0f};
            float m_hit{0.0f};                 // seconds of the hit left
            float m_transition{-1.0f};         // seconds into a transition; < 0: none
            bool m_spin{false};                // the transition is a spin, not a TV off
    };

    class tutorial_app final : public neutrino::application {
        neutrino::global_action m_quit{"Quit", {neutrino::key::escape}, [this] { quit(); }};

        public:
            tutorial_app()
                : neutrino::application(make_config()) {
            }

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <shake_scene>();
            }

        private:
            static neutrino::application_config make_config() {
                neutrino::application_config cfg;
                cfg.title = "Neutrino Drawing Tutorial 08 - Shake and Transitions";
                cfg.width = 2 * screen_w;
                cfg.height = 2 * screen_h;
                cfg.flags = neutrino::window_flags::resizable;
                cfg.logical_size = neutrino::dim{screen_w, screen_h};
                cfg.scale = neutrino::scale_mode::integer_scale;
                return cfg;
            }
    };
}

NEUTRINO_MAIN(tutorial_app)
