//
// Neutrino Drawing Tutorial 06: Layers
//
// A night lake drawn into three layers: the scenery, drawn once and kept; the boat, drawn
// every frame in a resolution of its own; a HUD, redrawn only when what it shows changes.
//
// Controls: Left/Right sail, Escape quits.
//
// ==========================================================================================
// THEORY: WHY DRAW INTO LAYERS
// ==========================================================================================
//
// Drawing in neutrino is immediate: a draw call renders when it is called. A scene without
// layers draws every frame straight onto its picture, which is cleared every frame. That is
// simple, and enough until a scene wants one of these:
//
// - To keep a picture. Scenery that costs a lot to draw and never changes, or a HUD that
//   changes once in a while, must be drawn again every frame if the screen is cleared every
//   frame.
// - A picture in another resolution: a pixel-art world at 320x180 under text at 640x360.
// - To move, fade or blend one part of the picture and not the rest: a shake that leaves the
//   HUD still (tutorial 08), light that adds to what is below (tutorial 07).
// - An order on screen that is not the order of the code: the HUD on top even when it is
//   drawn first.
//
// The answer, in game engines as in paint programs, is layers: pictures off the screen
// (textures that can be drawn into, "render targets"), each drawn into on its own, then
// combined bottom to top into the final picture. Combining is compositing, and what does it
// is the compositor:
//
//        layers (textures)                          the scene's picture
//
//     3  [ HUD            ] ---.
//     2  [ world, 320x180 ] ---+---> compositor ---> [ canvas ] ---> window
//     1  [ scenery        ] ---'
//
// ==========================================================================================
// HOW THIS SCENE IS BUILT
// ==========================================================================================
//
// m_scenery, on demand. The sky, the stars, the moon, the mountains and the hills
//   (night_lake::draw_scenery()) take a few thousand lines and rectangles. Drawn once, they
//   stay in the layer's texture, and each frame costs one copy of it.
//
// m_world, every frame, 320x180. The boat moves and bobs, so it is drawn anew each frame.
//   The layer is cleared at its first push in a frame, so nothing of the last frame's boat
//   is left. Its texture is 320x180 pixels and the boat is drawn in those pixels; combined,
//   the layer is stretched over the 640x360 screen, so one world pixel covers 2x2 render
//   units and the boat looks chunky next to the finer scenery. It also moves in whole world
//   pixels: steps of two render units.
//
// m_hud, on demand. The speed, as text: neutrino::draw_text() draws each letter as a quad
//   from the font's texture, here the 8x8 BIOS font that night_lake::bios_text registers
//   while the scene lives. The layer is redrawn only when the speed shown changes: every
//   frame while Left or Right is held, otherwise never. HUD DRAWN counts the redraws.
//
// ==========================================================================================
// IN NEUTRINO
// ==========================================================================================
//
// Declaring. declare_layer(settings), called in the scene's constructor, adds a layer above
// those declared before it and returns its layer_id. The declaration order is the order the
// layers are combined in. Declaring takes no texture: a layer takes one from the engine's
// texture pool at its first push. layer_settings has three fields, each with a default:
//
//   size    Unset: the layer mirrors the scene's picture. It has the pixel size of the
//           window (1280x720 here, a 640x360 screen scaled 2x) and the same mapping of
//           render units, so a rectangle drawn into it lands where it would on the screen.
//           It follows the window through resizes. Set: a texture of that many pixels,
//           drawn into in its own pixels.
//   redraw  every_frame (the default) or on_demand; see below.
//   style   how the layer is drawn when combined (tutorials 07 and 08).
//
// The base layer. The first declare_layer() also makes a hidden base layer under all the
// others. Drawing with no layer pushed goes there. This scene draws nothing on it.
//
// Drawing into a layer. WITH_LAYER(id) { ... } pushes the layer for the block: every draw
// inside goes into it, and the layer is popped when the block ends, even by an exception. It
// is push_layer(id) and pop_layer() as a block. Pushes nest, and never change the order the
// layers are combined in. Each push switches the GPU's render target, which flushes the
// renderer's queue of draws, so push each layer once a frame.
//
// every_frame and on_demand:
//
//                               every_frame                 on_demand
//   at its first push in        it is cleared               it keeps what it had;
//   a frame                                                 new draws add to it
//   in a frame that does        nothing of it shows         its old contents show
//   not push it
//   it is emptied               every frame                 by clear() only
//   its texture                 goes back to the pool in    is kept every frame
//                               a frame that does not
//                               push it
//
// needs_redraw(id) is true while an on-demand layer holds nothing its owner drew: in its
// first frame, after the window is resized (for a layer that mirrors the picture), and
// after the GPU lost its render targets. Then draw all of it again. It stays true until the
// end of a frame that pushes the layer, so it gives one answer for the whole frame. Until
// then the layer is not combined: you see nothing rather than stale pixels. For an
// every-frame layer it is always false.
//
// clear() empties the layer being drawn into, to transparent. An on-demand layer keeps
// everything drawn into it, so a HUD that changes is cleared before it is drawn again.
//
// Resolution. A layer with a size of its own is drawn into without the screen's mapping:
// (0, 0) to (319, 179) are its pixels. Combined, it is stretched over the render area (the
// screen without the letterbox bars). Textures in neutrino are nearest-filtered: a world
// pixel becomes a crisp 4x4 block of window pixels, not a blur.
//
// Combining. After render() returns, the scene's compositor draws the layers onto the
// scene's picture, its canvas. This scene keeps the default compositor: each layer that has
// something to show (pushed this frame, or on demand and not needing a redraw), in
// declaration order, with its own style. Then the canvas is copied into the window.
//
// What a layer costs: its texture, 1280x720x4 bytes (3.5 MB) for a layer that mirrors the
// picture, 320x180x4 (225 KB) for the world; and one textured quad a frame to combine it.
//
// The frame. fixed_update() runs at a fixed rate (120 times a second by default) and changes
// the scene's state; render() runs once a frame and draws from that state.
//
// ==========================================================================================
// TRY
// ==========================================================================================
//
// - Resize the window: the scenery and the HUD are drawn again, and HUD DRAWN goes up.
// - Remove the clear() from the HUD: each new speed is drawn over the old ones.
// - Make m_scenery every_frame: needs_redraw() is then always false, the layer is never
//   pushed, and the scenery never shows.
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
#include <string>

namespace {
    using namespace night_lake;

    class layers_scene final : public neutrino::base_scene {
        public:
            layers_scene()
                // Each layer_settings field has a default: a layer as big as the screen,
                // cleared every frame, drawn as it is.
                : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_world(declare_layer({.size = neutrino::dim{world_w, world_h}})),
                  m_hud(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                const float seconds = dt.count();
                m_time += seconds;
                if (in.held(neutrino::key::left)) {
                    m_speed = std::max(-max_speed, m_speed - 60.0f * seconds);
                }
                if (in.held(neutrino::key::right)) {
                    m_speed = std::min(max_speed, m_speed + 60.0f * seconds);
                }
                // The boat crosses the world and comes back at the other side.
                m_boat_x = std::fmod(m_boat_x + m_speed * seconds + world_w, static_cast <float>(world_w));
            }

            void render() override {
                // On demand: drawn the first time, and after that only if the layer lost it.
                if (neutrino::needs_redraw(m_scenery)) {
                    WITH_LAYER(m_scenery) {
                        draw_scenery();
                    }
                }

                // Every frame: the layer is cleared at its first push, so it holds this frame's
                // boat only. What is drawn into it is in its own pixels, 320x180.
                WITH_LAYER(m_world) {
                    draw_boat(static_cast <int>(m_boat_x), waterline + bob(m_time), m_speed < 0.0f ? -1 : 1);
                }

                // On demand, and redrawn when the speed it shows changes. An on-demand layer
                // keeps what was drawn into it before, so clear() empties it first.
                const int speed = static_cast <int>(std::lround(m_speed));
                if (speed != m_shown_speed || neutrino::needs_redraw(m_hud)) {
                    m_shown_speed = speed;
                    ++m_hud_draws;
                    WITH_LAYER(m_hud) {
                        neutrino::clear();
                        neutrino::draw_text(point{16, 16}, "SPEED " + std::to_string(speed), m_font,
                                            {.color = text_on, .scale = 2.0f});
                        neutrino::draw_text(point{16, 40}, "HUD DRAWN: " + std::to_string(m_hud_draws), m_font,
                                            {.color = text_key});
                        draw_key_bar(m_font, "LEFT/RIGHT SAIL   ESC QUIT");
                    }
                }
            }

        private:
            static constexpr float max_speed = 60.0f; // world pixels per second

            neutrino::layer_id m_scenery;
            neutrino::layer_id m_world;
            neutrino::layer_id m_hud;
            bios_text m_font;

            float m_time{0.0f};
            float m_boat_x{world_w / 2.0f};             // in world pixels
            float m_speed{20.0f};                       // world pixels per second
            int m_shown_speed{0};
            int m_hud_draws{0};
    };

    class tutorial_app final : public neutrino::application {
        neutrino::global_action m_quit{"Quit", {neutrino::key::escape}, [this] { quit(); }};

        public:
            tutorial_app()
                : neutrino::application(make_config()) {
            }

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <layers_scene>();
            }

        private:
            static neutrino::application_config make_config() {
                neutrino::application_config cfg;
                cfg.title = "Neutrino Drawing Tutorial 06 - Layers";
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
