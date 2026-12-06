//
// Neutrino Drawing Tutorial 11: A Pause Overlay
//
// P pauses the lake: a veil dims it, and the frozen lake is shown again on a card.
//
// Controls: P pauses and resumes, Escape quits.
//
// ==========================================================================================
// THEORY: A STACK OF SCENES
// ==========================================================================================
//
// A game is made of screens: a title, the play, a pause menu, a dialog. The screens stack: a
// pause menu opens over the play and closes back to it. Engines keep a stack of scenes (a
// pushdown automaton of game states): push a scene to open it on top, pop it to go back to
// the one below. A scene says what happens to those below it while it is on top. Are they
// still drawn? An overlay lets them show. Are they still updated? A pause stops them. Do
// they still get the input?
//
// Pausing is not hiding: the game below is still drawn, so it shows, but its simulation
// stops, so it stands still. An overlay often wants more than to draw over it: to blur it,
// darken it, show it small. For that it needs the finished picture of the scenes below, as a
// texture it can draw.
//
// ==========================================================================================
// HOW THIS SCENE IS BUILT
// ==========================================================================================
//
// lake_scene: the scenery (on demand), the boat and the buoys (every frame), the key bar. P
// pushes a pause_scene. Its flags are the default, hides_below | pauses_below, those of a
// full-screen scene; at the bottom of the stack there is nothing for them to hide or pause.
//
// pause_scene: flags pauses_below only. One on-demand layer, the veil: translucent black
// (alpha 170) over the whole screen, with PAUSED and P RESUMES. Its compositor draws the
// veil, then the lake's finished picture onto a card 400x225 (0.625 of the screen), bobbing
// gently, with a shadow and a frame. P pops it.
//
// In the window, bottom to top:
//
//   the lake's picture    copied as it is: the bottom scene
//   the pause's picture   blended over it: the veil dims the lake to a third, and the card
//                         shows it whole and bright
//
// ==========================================================================================
// IN NEUTRINO
// ==========================================================================================
//
// push_scene(std::make_unique<pause_scene>()) and pop_scene()
// (<neutrino/scene/scene_transitions.hh>) put a scene on top of the stack and take it off.
//
// flags() says what a scene does to the scenes below it (scene_flags, base_scene.hh):
//
//   hides_below   they are not drawn: this scene covers the screen
//   pauses_below  they are not updated: their fixed_update() stops. The scene directly
//                 below gets on_pause() when this one is pushed and on_resume() when it is
//                 popped
//   passes_input  they get the input too; otherwise only the top scene does
//
// The default, hides_below | pauses_below, is a full-screen scene. Flags other than
// passes_input must not change while the scene is on the stack.
//
// A frame. The engine goes through the visible scenes bottom to top. Each renders, its
// compositor combines its layers into its picture (its canvas), and only then does the scene
// above it render. So while the pause scene's compositor runs, the lake's picture of this
// very frame is finished. Then the pictures are drawn into the window, bottom to top: copied
// as they are if their scene hides what is below, blended over it otherwise.
//
// below(). In a compositor, c.below() is the pictures of the visible scenes below this one,
// bottom to top, leaving out those with nothing drawn: a span of const texture pointers.
// Here it holds one, the lake's. draw_texture(*tex, card) draws it stretched onto the card,
// nearest-filtered. The pictures are read-only and valid only during the call. A compositor
// sees other scenes only through their pictures, never through their layers.
//
// Paused, but drawn. The lake's render() still runs every frame; only its fixed_update()
// stops. m_time and the boat's place stand still, so every frame draws the same picture. A
// scene that draws only from the state fixed_update() keeps freezes whole when paused.
//
// Input. Only the top scene gets the input, so while paused P reaches the pause scene, which
// pops itself. Escape is a global action of the application: it fires before any scene sees
// the input, whatever scene is on top.
//
// The dim. A scene's layers are combined onto its own picture, never onto the scenes below,
// so the pause scene cannot darken the lake with a mul layer. It dims it the way any overlay
// does: its translucent black is blended over the lake's picture in the window.
//
// ==========================================================================================
// TRY
// ==========================================================================================
//
// - Add scene_flags::hides_below to the pause scene's flags: the lake is no longer drawn,
//   below() is empty, and the veil is left on black.
// - Return scene_flags::none instead: the boat keeps sailing behind the veil and on the card.
// - Make the veil opaque (alpha 255): the lake behind it is gone, and only the card shows it.
//

#include <neutrino/application.hh>
#include <neutrino/entry_point.hh>
#include <neutrino/input/action.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_transitions.hh>
#include <neutrino/video/painter.hh>

#include <night_lake.hh>

#include <cmath>
#include <memory>

namespace {
    using namespace night_lake;

    class pause_scene final : public neutrino::base_scene {
        public:
            pause_scene()
                : m_veil(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
                set_compositor([this](neutrino::composition& c) {
                    c.draw_layer(m_veil);
                    // The pictures of the visible scenes below, bottom to top: here the lake.
                    if (c.below().empty() || c.below().back() == nullptr) {
                        return;
                    }
                    const neutrino::texture* lake = c.below().back();
                    const int lift = static_cast <int>(std::lround(4.0f * std::sin(m_time * 1.6f)));
                    const rect card{screen_w / 2 - 200, 82 + lift, 400, 225};
                    neutrino::draw_rect_fill(rect{card.x + 6, card.y + 8, card.w, card.h}, color{0, 0, 0, 120});
                    neutrino::draw_rect_fill(rect{card.x - 3, card.y - 3, card.w + 6, card.h + 6}, text_key);
                    neutrino::draw_texture(*lake, card);
                });
            }

            // An overlay that stops the scenes below: drawn, but not updated. Without
            // hides_below, they show under it.
            [[nodiscard]] neutrino::scene_flags flags() const override {
                return neutrino::scene_flags::pauses_below;
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                m_time += dt.count();
                if (in.pressed(neutrino::key::p)) {
                    neutrino::pop_scene();
                }
            }

            void render() override {
                if (neutrino::needs_redraw(m_veil)) {
                    WITH_LAYER(m_veil) {
                        neutrino::draw_rect_fill(screen, color{0, 0, 0, 170});
                        neutrino::draw_text(point{screen_w / 2, 30}, "PAUSED", m_font,
                                            {.color = text_on, .align = neutrino::text_align::center,
                                             .scale = 3.0f});
                        neutrino::draw_text(point{screen_w / 2, 318}, "P RESUMES", m_font,
                                            {.color = text_key, .align = neutrino::text_align::center});
                    }
                }
            }

        private:
            neutrino::layer_id m_veil;
            bios_text m_font;
            float m_time{0.0f};
    };

    class lake_scene final : public neutrino::base_scene {
        public:
            lake_scene()
                : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_world(declare_layer({.size = neutrino::dim{world_w, world_h}})),
                  m_keys(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                const float seconds = dt.count();
                m_time += seconds;
                m_boat_x = std::fmod(m_boat_x + 25.0f * seconds, static_cast <float>(world_w));
                if (in.pressed(neutrino::key::p)) {
                    neutrino::push_scene(std::make_unique <pause_scene>());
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
                        draw_key_bar(m_font, "P PAUSE   ESC QUIT");
                    }
                }
                WITH_LAYER(m_world) {
                    draw_buoys(0.0f, m_time);
                    draw_boat(static_cast <int>(m_boat_x), waterline + bob(m_time), 1);
                }
            }

        private:
            neutrino::layer_id m_scenery;
            neutrino::layer_id m_world;
            neutrino::layer_id m_keys;
            bios_text m_font;

            float m_time{0.0f};
            float m_boat_x{world_w / 3.0f};     // in world pixels
    };

    class tutorial_app final : public neutrino::application {
        neutrino::global_action m_quit{"Quit", {neutrino::key::escape}, [this] { quit(); }};

        public:
            tutorial_app()
                : neutrino::application(make_config()) {
            }

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <lake_scene>();
            }

        private:
            static neutrino::application_config make_config() {
                neutrino::application_config cfg;
                cfg.title = "Neutrino Drawing Tutorial 11 - A Pause Overlay";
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
