//
// Neutrino Drawing Tutorial 07: Blend Modes and Trails
//
// Fireflies with glowing trails, a sunset that colours everything, a vignette that darkens
// the edges: three layers, each combined with the picture below it in its own way.
//
// Controls: 1 trails, 2 sunset, 3 vignette, Escape quits.
//
// ==========================================================================================
// THEORY: BLEND MODES
// ==========================================================================================
//
// When a layer is combined, each of its pixels, the source S, meets the pixel already there,
// the destination D. A blend mode is the formula for the new D. With colour channels as
// numbers from 0 to 1, and S.a the source's alpha:
//
//   blend (normal)  D = S + D * (1 - S.a)        a translucent picture over another
//   add             D = S + D                    light: glows, fire, sparks
//   mul             D = S * D + D * (1 - S.a)    darkness, shadows
//   mod             D = S * D                    a colour over everything below
//   none            D = S                        an opaque copy, the cheapest
//
// These are the forms for premultiplied colour, where a pixel's colour is already multiplied
// by its alpha: half-transparent white is stored as (0.5, 0.5, 0.5, 0.5). A layer's texture
// holds premultiplied colour, because it starts transparent and drawing into it with some
// alpha leaves colour times alpha. Combining it with the textbook straight-alpha formula,
// D = S * S.a + D * (1 - S.a), would multiply by alpha a second time and darken every
// translucent edge.
//
// Add. Adding can only brighten, and black (0) adds nothing. Light behaves so: two lamps on
// a wall light it with the sum of their light. A firefly adds its light to the sky behind
// it, and a layer that is black wherever there is no firefly leaves the picture alone there.
// (Inside the layer the fireflies are drawn with normal blending: one that crosses another
// covers it. Only the layer as a whole is added.)
//
// Multiply: mul and mod. Multiplying by numbers from 0 to 1 can only darken, and white (1)
// leaves the picture as it is. This is a coloured filter, a gel on a lamp: an orange-to-pink
// gradient multiplied with the night keeps every shape and warms every colour; a picture
// that is white in the middle and dusky at the edges darkens only the edges. The two differ
// in alpha. mul takes it into account: a transparent pixel (S = 0, S.a = 0) gives D, no
// change. mod ignores it: a transparent pixel (S = 0) gives black.
//
// ==========================================================================================
// THEORY: TRAILS
// ==========================================================================================
//
// A trail is what an old CRT screen or a long camera exposure shows: what moves leaves a
// fading image behind. It is made with feedback: instead of clearing the picture each frame,
// darken what is there by a fraction a and draw the new frame over it. What was drawn n
// fades ago keeps (1 - a)^n of its brightness, an exponential decay. Here a fade takes away
// a = 66/255, about 26%, every 0.06 s: a trail falls to a third in about 0.2 s and below a
// tenth in half a second.
//
// The catch is 8-bit colour. A channel holds whole numbers from 0 to 255, and the GPU rounds
// each result. Darkening a value v by a fraction a gives v * (1 - a), and when v * a is less
// than one half that rounds back to v: the value never moves again. A fade of 2% each frame
// leaves every value below 25 stuck for ever, a dull haze wherever a firefly has been. A fade
// of 26% leaves only the value 1 stuck (1 * 0.26 < 0.5), which cannot be seen. So the fade
// comes in big steps now and then, not in small ones every frame.
//
// ==========================================================================================
// HOW THIS SCENE IS BUILT
// ==========================================================================================
//
//   5  m_keys       on demand  blend   the key bar
//   4  m_vignette   on demand  mul     white middle, dusky edges: darkens the edges
//   3  m_sunset     on demand  mod     orange to pink: colours everything below it
//   2  m_fireflies  on demand  add     the fireflies and their trails
//   1  m_scenery    on demand  blend   sky, lake, mountains, hills
//
// Only the fireflies are drawn every frame, into m_fireflies. With trails off, the layer is
// cleared and the fireflies drawn. With trails on, every 0.06 s a black rectangle at alpha
// 66 is drawn over the whole layer (the fade), and the fireflies are drawn at their new
// places every frame.
//
// The fade is black drawn with normal blending into the layer, which also raises the
// layer's alpha: the faded parts become black and opaque. That works only because the layer
// is added: add ignores the layer's alpha and adds its colour, and black adds nothing. A
// trails layer combined with normal blending would cover the scene with a black sheet.
//
// The sunset and the vignette are drawn once and never change. Keys 2 and 3 fade them in and
// out by changing their opacity in fixed_update(), by 1.2 a second: a fade takes a little
// under a second.
//
// ==========================================================================================
// IN NEUTRINO
// ==========================================================================================
//
// Blend modes. A layer's blend is part of its style, given at declaration as
// layer_settings::style.blend, or changed later through style_of(id).blend. The values, in
// <neutrino/video/blend_mode.hh>, are none, blend (the default), add, mul and mod. Layer
// textures hold premultiplied colour, and the engine combines each with the premultiplied
// form of its blend: there is no form to choose.
//
// Clear colours. A layer is cleared to transparent, except a mod layer: mod ignores alpha,
// so a transparent pixel, black, would turn what is below it black. A mod layer is cleared
// to opaque white, which changes nothing.
//
// Opacity. style.opacity, from 0 to 1, scales the layer's colour as well as its alpha, so it
// fades every blend toward no change: add toward adding nothing, mul toward multiplying by
// 1. mod ignores alpha and cannot fade, so below full opacity the engine combines a mod
// layer with mul instead, which gives D * (1 - o + c * o) for an opaque pixel of colour c at
// opacity o: the colour faded by o. style.tint multiplies the layer's colour the same way;
// tutorial 08 flashes the picture red with it.
//
// style_of(id) is live: the compositor reads the style when it runs, after render(). An
// animated style needs no redraw: the sunset is drawn once, and only its opacity changes. A
// layer at opacity 0 is still combined, at the cost of one quad; a compositor of your own
// can skip it instead (tutorial 12 does).
//
// A layer is isolated. Blend modes inside a layer see only that layer: a mul rectangle drawn
// into the vignette layer would multiply the vignette, not the scene. A layer's blend acts
// on the layers below it only when it is combined.
//
// Order matters for mul and mod: they act on what is below them when they are combined. The
// sunset colours the fireflies, which are below it; the key bar, above it, keeps its
// colours.
//
// ==========================================================================================
// TRY
// ==========================================================================================
//
// - Fade a little every frame: fade_every = 0.0f, fade_alpha = 5. A haze stays wherever the
//   fireflies have been.
// - Declare m_fireflies with the default blend instead of add: within a second the fades
//   turn the layer into black that hides the scene.
// - Declare m_keys before m_sunset: the key bar turns orange.
//

#include <neutrino/application.hh>
#include <neutrino/entry_point.hh>
#include <neutrino/input/action.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/video/painter.hh>

#include <night_lake.hh>

#include <algorithm>
#include <cstdint>
#include <memory>

namespace {
    using namespace night_lake;

    // Moves @p value towards @p target by at most @p step.
    void approach(float& value, float target, float step) {
        value += std::clamp(target - value, -step, step);
    }

    class blend_modes_scene final : public neutrino::base_scene {
        public:
            blend_modes_scene()
                : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_fireflies(declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                             .style = {.blend = neutrino::blend_mode::add}})),
                  m_sunset(declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                          .style = {.blend = neutrino::blend_mode::mod, .opacity = 0.0f}})),
                  m_vignette(declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                            .style = {.blend = neutrino::blend_mode::mul}})),
                  m_keys(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                const float seconds = dt.count();
                m_time += seconds;
                if (in.pressed(neutrino::key::num_1)) {
                    m_trails = !m_trails;
                }
                if (in.pressed(neutrino::key::num_2)) {
                    m_sunset_on = !m_sunset_on;
                }
                if (in.pressed(neutrino::key::num_3)) {
                    m_vignette_on = !m_vignette_on;
                }
                // A fade takes a little under a second.
                approach(style_of(m_sunset).opacity, m_sunset_on ? 1.0f : 0.0f, 1.2f * seconds);
                approach(style_of(m_vignette).opacity, m_vignette_on ? 1.0f : 0.0f, 1.2f * seconds);
            }

            void render() override {
                // The pictures that never change are drawn once.
                if (neutrino::needs_redraw(m_scenery)) {
                    WITH_LAYER(m_scenery) {
                        draw_scenery();
                    }
                }
                if (neutrino::needs_redraw(m_sunset)) {
                    WITH_LAYER(m_sunset) {
                        draw_sunset();
                    }
                }
                if (neutrino::needs_redraw(m_vignette)) {
                    WITH_LAYER(m_vignette) {
                        draw_vignette();
                    }
                }
                if (neutrino::needs_redraw(m_keys)) {
                    WITH_LAYER(m_keys) {
                        draw_key_bar(m_font, "1 TRAILS   2 SUNSET   3 VIGNETTE   ESC QUIT");
                    }
                }

                // The fireflies, drawn every frame over what the layer kept from before
                // (THEORY: TRAILS).
                WITH_LAYER(m_fireflies) {
                    if (!m_trails || neutrino::needs_redraw(m_fireflies)) {
                        // No trails, or nothing kept: start from a transparent layer.
                        neutrino::clear();
                        m_faded_at = m_time;
                    } else if (m_time - m_faded_at >= fade_every) {
                        // The fade: a big step now and then, not a small one every frame,
                        // which 8-bit rounding would stop short of black. The black also makes
                        // the layer opaque, which add ignores.
                        neutrino::draw_rect_fill(screen, color{0, 0, 0, fade_alpha});
                        m_faded_at = m_time;
                    }
                    draw_fireflies(m_flies, m_time);
                }
            }

        private:
            static constexpr float fade_every = 0.06f;        // seconds
            static constexpr std::uint8_t fade_alpha = 66;    // takes away about a quarter

            neutrino::layer_id m_scenery;
            neutrino::layer_id m_fireflies;
            neutrino::layer_id m_sunset;
            neutrino::layer_id m_vignette;
            neutrino::layer_id m_keys;
            bios_text m_font;

            fireflies m_flies{make_fireflies()};
            float m_time{0.0f};
            float m_faded_at{0.0f};
            bool m_trails{true};
            bool m_sunset_on{false};
            bool m_vignette_on{true};
    };

    class tutorial_app final : public neutrino::application {
        neutrino::global_action m_quit{"Quit", {neutrino::key::escape}, [this] { quit(); }};

        public:
            tutorial_app()
                : neutrino::application(make_config()) {
            }

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <blend_modes_scene>();
            }

        private:
            static neutrino::application_config make_config() {
                neutrino::application_config cfg;
                cfg.title = "Neutrino Drawing Tutorial 07 - Blend Modes and Trails";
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
