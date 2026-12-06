//
// Neutrino Drawing Tutorial 10: Reflection and Haze
//
// The hills and the sky reflected in the lake, rippling, and the land wavering in a heat
// haze. Both are the scenery layer drawn again, in pieces.
//
// Controls: 1 reflection, 2 ripples, 3 haze, Escape quits.
//
// ==========================================================================================
// THEORY: REFLECTION
// ==========================================================================================
//
// Still water is a mirror. Seen from the shore, a point d units above the waterline shows d
// units below it: the reflection is the picture flipped about the shoreline. It is fainter
// than what it reflects, because water reflects part of the light and lets the rest in, and
// the part grows as the angle between the view and the water gets flatter (Fresnel's law).
// Near the far shore you look across the water at a flat angle and see a strong reflection;
// near you, looking down into it, a weak one. On the screen the reflection fades toward the
// bottom. The water also tints it.
//
// Ripples break the mirror into horizontal bands, each pushed sideways a little. Near waves
// look bigger, so the push grows toward the bottom of the screen. A sine of the depth d and
// the time t, shift = A(d) * sin(2.4 t + 0.25 d), makes waves that run down the lake.
//
// ==========================================================================================
// THEORY: HEAT HAZE
// ==========================================================================================
//
// Air of uneven temperature bends light unevenly, so what is behind it wavers: each row of
// the picture seems pushed sideways, by an amount that changes from row to row and from
// moment to moment: shift = 2.5 * sin(6 t + 0.15 y).
//
// Both effects are an old trick of 8- and 16-bit machines and of the demoscene: change the
// horizontal scroll on every scanline (raster effects; the SNES did it with HDMA). Here a
// scanline is a strip two render units high, drawn as one piece of a layer.
//
// ==========================================================================================
// HOW THIS SCENE IS BUILT
// ==========================================================================================
//
// One on-demand layer holds the scenery, drawn once; another, the key bar. The compositor
// draws the scenery whole, then on top of it:
//
// The still reflection is one piece: the band of scenery just above the shore, as high as
// the lake (110 units), drawn onto the lake upside down, at opacity 0.35, tinted blue:
//
//          source (rows 140-249)                destination (rows 250-359)
//   140 +----------------------+           250 +----------------------+
//       | band, right way up   |  flipped      | band, upside down    |
//   250 +----------------------+  ------->  360 +----------------------+
//            the shore                              the bottom
//
// The rippling reflection is the same band in strips two units high. The strip at depth d
// below the shore (destination rows 250+d and 251+d) is the strip as far above it (source
// rows 248-d and 249-d), flipped. Strips taken in reverse order and each flipped give
// exactly the mirror of the band, whatever their height; thin strips are what let each have
// a shift and an opacity of its own. The opacity goes from 0.45 at the shore to 0.15 at the
// bottom, the ripple's reach from 0.5 to 4 units.
//
// The haze is the land from row 120 to the shore drawn again over itself, in strips two
// units high, each shifted sideways. A strip that moves away from an edge of the screen
// leaves a gap a few units wide there; the scenery drawn whole beneath fills it.
//
// ==========================================================================================
// IN NEUTRINO
// ==========================================================================================
//
// Each piece is one call, c.draw_layer(m_scenery, style), whose style gives:
//
//   source       the strip, in render units, as this layer mirrors the picture
//   destination  where it lands, shifted by the ripple or the haze
//   flip         flip_mode::vertical turns the piece upside down inside its own
//                rectangle; the flip does not move it. A diagonal flip is refused
//   opacity      0 to 1; with the default blend it scales colour and alpha alike
//   tint         multiplies the colour: water_tint (170, 200, 255) keeps the blue and
//                takes away some red and green
//
// A style given to draw_layer() is used instead of the layer's own, and what it leaves out
// takes the default: normal blend, no offset, no scale. The pieces read the layer's texture
// and never change it: the scenery was drawn once, and the reflection and the haze are ways
// of copying it. With the rippling reflection and the haze on, a frame draws about 120
// quads.
//
// Pieces are placed in whole render units, since a rect holds whole numbers. One unit is two
// window pixels here, so a strip two units high is four rows of pixels.
//
// ==========================================================================================
// TRY
// ==========================================================================================
//
// - Make the strips 10 units high (step d by 10, 10 rows each): the mirror stays exact, the
//   ripples turn blocky.
// - Take the flip out of the still reflection: the lake repeats the band right way up, and
//   a seam shows at the shore.
// - Raise the haze's 2.5 to 8: the land swims.
//

#include <neutrino/application.hh>
#include <neutrino/entry_point.hh>
#include <neutrino/input/action.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/video/painter.hh>

#include <night_lake.hh>

#include <cmath>
#include <memory>

namespace {
    using namespace night_lake;

    constexpr int lake_h = screen_h - horizon;   // the lake's height, and the reflection's
    constexpr int haze_top = 120;                // the haze is from here down to the shore

    class reflection_scene final : public neutrino::base_scene {
        public:
            reflection_scene()
                : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_keys(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
                set_compositor([this](neutrino::composition& c) {
                    c.draw_layer(m_scenery);
                    if (m_haze) {
                        draw_haze(c);
                    }
                    if (m_reflection) {
                        if (m_ripples) {
                            draw_rippling_reflection(c);
                        } else {
                            draw_still_reflection(c);
                        }
                    }
                    c.draw_layer(m_keys);
                });
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                m_time += dt.count();
                if (in.pressed(neutrino::key::num_1)) {
                    m_reflection = !m_reflection;
                }
                if (in.pressed(neutrino::key::num_2)) {
                    m_ripples = !m_ripples;
                }
                if (in.pressed(neutrino::key::num_3)) {
                    m_haze = !m_haze;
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
                        draw_key_bar(m_font, "1 REFLECTION   2 RIPPLES   3 HAZE   ESC QUIT");
                    }
                }
            }

        private:
            // The still reflection (see HOW THIS SCENE IS BUILT): the band above the shore, as
            // high as the lake, flipped onto the lake in one piece.
            void draw_still_reflection(neutrino::composition& c) const {
                c.draw_layer(m_scenery, {.opacity = 0.35f,
                                         .tint = water_tint,
                                         .flip = neutrino::flip_mode::vertical,
                                         .source = rect{0, horizon - lake_h, screen_w, lake_h},
                                         .destination = rect{0, horizon, screen_w, lake_h}});
            }

            // The rippling reflection: the same band in strips two units high. The strip at
            // depth d below the shore is the strip as far above it, flipped; each strip has
            // its own opacity and its own shift.
            void draw_rippling_reflection(neutrino::composition& c) const {
                for (int d = 0; d < lake_h; d += 2) {
                    const float depth = static_cast <float>(d) / static_cast <float>(lake_h); // 0 → 1
                    const float swing = 0.5f + 3.5f * depth;            // deeper, wider ripples
                    const int shift = static_cast <int>(std::lround(swing * std::sin(m_time * 2.4f + static_cast <float>(d) * 0.25f)));
                    c.draw_layer(m_scenery, {.opacity = 0.45f - 0.3f * depth,
                                             .tint = water_tint,
                                             .flip = neutrino::flip_mode::vertical,
                                             .source = rect{0, horizon - d - 2, screen_w, 2},
                                             .destination = rect{shift, horizon + d, screen_w, 2}});
                }
            }

            // The land again over itself, in strips shifted sideways. Where a strip moves
            // away from an edge, the scenery drawn whole beneath it fills the gap.
            void draw_haze(neutrino::composition& c) const {
                for (int y = haze_top; y < horizon; y += 2) {
                    const int shift = static_cast <int>(std::lround(2.5f * std::sin(m_time * 6.0f + static_cast <float>(y) * 0.15f)));
                    c.draw_layer(m_scenery, {.source = rect{0, y, screen_w, 2},
                                             .destination = rect{shift, y, screen_w, 2}});
                }
            }

            neutrino::layer_id m_scenery;
            neutrino::layer_id m_keys;
            bios_text m_font;

            float m_time{0.0f};
            bool m_reflection{true};
            bool m_ripples{true};
            bool m_haze{false};
    };

    class tutorial_app final : public neutrino::application {
        neutrino::global_action m_quit{"Quit", {neutrino::key::escape}, [this] { quit(); }};

        public:
            tutorial_app()
                : neutrino::application(make_config()) {
            }

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <reflection_scene>();
            }

        private:
            static neutrino::application_config make_config() {
                neutrino::application_config cfg;
                cfg.title = "Neutrino Drawing Tutorial 10 - Reflection and Haze";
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
