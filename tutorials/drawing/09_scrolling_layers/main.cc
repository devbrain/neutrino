//
// Neutrino Drawing Tutorial 09: Scrolling Layers
//
// The boat sails past mountains and hills that move at different speeds and never end.
//
// Controls: Left/Right sail, Escape quits.
//
// ==========================================================================================
// THEORY: PARALLAX
// ==========================================================================================
//
// From a moving train, the posts by the track rush past, the hills drift and the moon seems
// to stand still: the farther a thing is, the slower it crosses the view. Its speed on the
// screen is proportional to one over its distance. Games fake depth with this by sliding
// flat layers at different speeds, parallax scrolling:
//
//   layer        factor    moves, when the world moves 100 units
//   sky, moon     0.05       5
//   mountains     0.2       20
//   hills         0.5       50
//   buoys         1.0      100   the world itself
//   boat          -          0   the view follows it
//
// ==========================================================================================
// THEORY: WRAPPING
// ==========================================================================================
//
// The layers are only as wide as the screen, yet scroll for ever. A layer scrolled left by s
// units shows its columns s to W-1 at the left of the screen, and its columns 0 to s-1 after
// them. The picture repeats like a tile, and the scroll is taken modulo the width W:
//
//              the layer                                the screen
//   0             s               W        0             W-s              W
//   +-------------+---------------+        +---------------+-------------+
//   |      A      |       B       |  -->   |       B       |      A      |
//   +-------------+---------------+        +---------------+-------------+
//
// A tile's left and right edges must match, or the seam shows. The ridges are sums of sines
// whose periods divide the width: sin(2 pi k x / W) has the same value at x = 0 and x = W.
// A tree that crosses an edge is drawn on both sides (night_lake.hh).
//
// The scroll is a whole number of render units, since a rect holds whole numbers: s is
// rounded down. The % of C++ keeps the sign of what it divides, so ((s % W) + W) % W brings
// a negative s, from sailing left, back into 0 to W-1.
//
// ==========================================================================================
// HOW THIS SCENE IS BUILT
// ==========================================================================================
//
//   5  m_keys       on demand            the key bar
//   4  m_world      every frame, 320x180 the buoys and the boat
//   3  m_hills      on demand
//   2  m_mountains  on demand
//   1  m_sky        on demand            the sky and the lake
//
// The three scenery layers are drawn once. Every frame the scene's own compositor draws each
// of them in two parts, scrolled by its own factor, then the world and the key bar as they
// are. The buoys move by being drawn at new places in the world layer every frame; the boat
// stays in the middle.
//
// ==========================================================================================
// IN NEUTRINO
// ==========================================================================================
//
// A compositor of your own. set_compositor(f) replaces the default compositor with f, a
// function taking a composition&. The engine calls it every frame after render(), with the
// scene's picture, its canvas, as the target. Inside it:
//
//   c.draw_layer(id)          draws the layer with its own style, as the default does
//   c.draw_layer(id, style)   draws it with this style instead of its own
//
// each as often as you like. A layer the compositor does not draw is not shown, so this one
// draws the world and the key bar too. The composition is valid only during the call: keep
// nothing of it. Pushing a layer there is an error, since the layers are finished.
//
// source and destination. Two fields of a style pick the piece and its place:
//
//   source       the part of the layer to draw: in render units for a layer that mirrors
//                the picture, like everything drawn into it; in its own pixels for a layer
//                with a size of its own. Unset: all of it.
//   destination  where the part lands, in render units, stretched to fill it. Unset: in
//                place.
//
// draw_scrolled() gives each part the same size in both, so nothing is stretched: source
// (s, 0, W-s, H) lands at (0, 0), source (0, 0, s, H) at (W-s, 0). A style given to
// draw_layer() replaces the layer's own whole: the parts get the default blend, opacity and
// the rest.
//
// The engine draws in the canvas's own pixels, with the screen's mapping and clip turned
// off, so a part drawn in place lands on exactly the pixels it came from.
//
// What it costs. Each draw_layer() is one textured quad, a copy of a part of a texture: six
// quads a frame scroll the three layers, where redrawing them would take thousands of lines.
// That is why the scenery is drawn into layers once.
//
// ==========================================================================================
// TRY
// ==========================================================================================
//
// - Give every layer the factor 1: the depth is gone; it looks like a painted backdrop.
// - Leave out the second draw_layer() in draw_scrolled(): a gap opens at the right and grows.
// - Swap the factors of the mountains and the hills: the far ones move faster, and the
//   picture looks wrong at once.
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

namespace {
    using namespace night_lake;

    // Draws layer @p id scrolled left by @p s units, 0 <= s < screen_w, wrapped (THEORY:
    // WRAPPING). A style given to draw_layer() is used instead of the layer's own; here it
    // gives only which part of the layer is drawn (source) and where it lands (destination).
    void draw_scrolled(neutrino::composition& c, neutrino::layer_id id, int s) {
        const int right_part = screen_w - s;
        // Its right part, from s to its edge, at the left of the screen...
        c.draw_layer(id, {.source = rect{s, 0, right_part, screen_h},
                          .destination = rect{0, 0, right_part, screen_h}});
        // ...and its left part after it.
        if (s > 0) {
            c.draw_layer(id, {.source = rect{0, 0, s, screen_h},
                              .destination = rect{right_part, 0, s, screen_h}});
        }
    }

    class scrolling_scene final : public neutrino::base_scene {
        public:
            scrolling_scene()
                : m_sky(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_mountains(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_hills(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_world(declare_layer({.size = neutrino::dim{world_w, world_h}})),
                  m_keys(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
                set_compositor([this](neutrino::composition& c) {
                    draw_scrolled(c, m_sky, scrolled(0.05f));
                    draw_scrolled(c, m_mountains, scrolled(0.2f));
                    draw_scrolled(c, m_hills, scrolled(0.5f));
                    c.draw_layer(m_world);
                    c.draw_layer(m_keys);
                });
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                const float seconds = dt.count();
                m_time += seconds;
                if (in.held(neutrino::key::left)) {
                    m_speed = std::max(-max_speed, m_speed - 120.0f * seconds);
                }
                if (in.held(neutrino::key::right)) {
                    m_speed = std::min(max_speed, m_speed + 120.0f * seconds);
                }
                m_sailed += m_speed * seconds;
            }

            void render() override {
                if (neutrino::needs_redraw(m_sky)) {
                    WITH_LAYER(m_sky) {
                        draw_sky_and_lake();
                    }
                }
                if (neutrino::needs_redraw(m_mountains)) {
                    WITH_LAYER(m_mountains) {
                        draw_mountains();
                    }
                }
                if (neutrino::needs_redraw(m_hills)) {
                    WITH_LAYER(m_hills) {
                        draw_hills();
                    }
                }
                if (neutrino::needs_redraw(m_keys)) {
                    WITH_LAYER(m_keys) {
                        draw_key_bar(m_font, "LEFT/RIGHT SAIL   ESC QUIT");
                    }
                }
                // The boat stays in the middle; the buoys pass it at the world's own speed.
                WITH_LAYER(m_world) {
                    draw_buoys(m_sailed / 2.0f, m_time);
                    draw_boat(world_w / 2, waterline + bob(m_time), m_speed < 0.0f ? -1 : 1);
                }
            }

        private:
            static constexpr float max_speed = 180.0f; // render units per second

            // How far a layer moving at @p factor of the world's speed has scrolled, wrapped to
            // the screen's width: 0 <= result < screen_w.
            [[nodiscard]] int scrolled(float factor) const {
                const int s = static_cast <int>(std::floor(m_sailed * factor));
                return ((s % screen_w) + screen_w) % screen_w;
            }

            neutrino::layer_id m_sky;
            neutrino::layer_id m_mountains;
            neutrino::layer_id m_hills;
            neutrino::layer_id m_world;
            neutrino::layer_id m_keys;
            bios_text m_font;

            float m_time{0.0f};
            float m_sailed{0.0f};                       // render units
            float m_speed{60.0f};                       // render units per second
    };

    class tutorial_app final : public neutrino::application {
        neutrino::global_action m_quit{"Quit", {neutrino::key::escape}, [this] { quit(); }};

        public:
            tutorial_app()
                : neutrino::application(make_config()) {
            }

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <scrolling_scene>();
            }

        private:
            static neutrino::application_config make_config() {
                neutrino::application_config cfg;
                cfg.title = "Neutrino Drawing Tutorial 09 - Scrolling Layers";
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
