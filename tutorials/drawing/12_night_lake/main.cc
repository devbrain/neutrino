//
// Neutrino Drawing Tutorial 12: The Night Lake
//
// Tutorials 06 to 11 together in one scene, with one compositor:
// - the sky, the mountains and the hills scroll at three speeds and wrap (09);
// - the boat and the buoys live on a 320x180 world layer, under a full-resolution HUD that
//   is redrawn only when a toggle changes (06);
// - the fireflies leave trails on an add layer; a mod layer brings a sunset and a mul layer
//   a vignette, each fading through its opacity (07);
// - the scenery and the boat are reflected in the lake, rippling, and the land wavers in a
//   heat haze (10);
// - a hit shakes and reddens the picture, and the transitions shrink it or spin it (08);
// - P pushes the pause overlay, which shows the frozen lake on a card (11).
//
// Each effect is explained on its own in its tutorial. This one explains what is new when
// they meet: one picture drawn in hundreds of pieces must still shake, shrink and turn as one.
//
// Controls: 1 hit, 2 reflection, 3 haze, 4 trails, 5 sunset, 6 vignette, T transition,
// P pause, Left/Right sail, Escape quits.
//
// ==========================================================================================
// THEORY: MOVING A PICTURE DRAWN IN PIECES
// ==========================================================================================
//
// In tutorial 08 each layer is drawn whole, as one quad, and the shake and the transitions
// move that quad. Here a layer is drawn in pieces: a scrolled layer in two parts (09), a
// reflection or a haze in strips two units high (10). Each piece is a quad of its own. A
// transform given to each piece about its own centre would scatter the picture: every strip
// would shrink toward its own middle and turn about it, like the slats of a blind.
//
// The pieces must all be moved by one transform, about one point of the screen. Scaling and
// turning about a common pivot c, then moving by a common offset o,
//
//     p' = c + R(r) * S(s) * (p - c) + o
//
// is one map of the whole screen; applied to every point of every piece, it puts the pieces
// back together as one picture, moved. Two pieces that met before still meet after.
//
//      before: two pieces          after: scaled by 1/2 about c, together
//   +---------+---------+
//   |    A    |    B    |               +----+----+
//   |       c |         |               | A  c B  |
//   +---------+---------+               +----+----+
//
// That map is a camera: what a game's view does to the world, applied when the pieces are
// drawn rather than when they are made. The colour is the same story: a flash must tint
// every piece, including the reflection strips that already have a blue tint of their own.
// Tints multiply, so a strip's tint becomes its own times the camera's.
//
// The order of the layers is a little pipeline, the one most 2D games use:
//
//   scene (scenery, reflections, world)  ->  light (add)  ->  colour grade (mod)
//                                        ->  vignette (mul)  ->  HUD
//
// The grade colours the light too, the vignette darkens everything, and the HUD, drawn last
// and outside the camera, keeps its colours and its place.
//
// ==========================================================================================
// HOW THIS SCENE IS BUILT
// ==========================================================================================
//
//   8  m_hud       on demand              the keys, a toggle bright when on
//   7  m_vignette  on demand  mul         drawn once; faded in and out (key 6)
//   6  m_sunset    on demand  mod         drawn once; faded in and out (key 5)
//   5  m_sparks    on demand  add         the fireflies; faded, not cleared (key 4)
//   4  m_world     every frame, 320x180   the buoys and the boat
//   3  m_near      on demand              the hills, scrolled at 0.5
//   2  m_mid       on demand              the mountains, scrolled at 0.2
//   1  m_far       on demand              the sky and the lake, scrolled at 0.05
//
// The state. Each effect is a small struct with its state and an update(): voyage (speed
// and distance sailed), hit (time left, this step's offset), transition (time, TV or spin),
// fader (the sunset's and the vignette's opacity), trails (the fade's timing). fixed_update()
// turns the keys into calls on them, then updates each. The toggles also mark the HUD to be
// drawn again.
//
// render() draws the five pictures that never change once (keep()), the world every frame,
// the fireflies over their faded trails, and the HUD when a toggle changed.
//
// compose(), the compositor, starts from the camera of this frame, camera_of(hit,
// transition): the hit's offset and tint, the transition's scale, angle and pivot. Then, in
// this order, every piece through the camera:
//
//   1. the scenery: m_far in two parts; m_mid and m_near in two parts each, or with the haze
//      in strips two units high, each shifted, each in two parts;
//   2. the reflections, if on: the three scenery layers in flipped strips under the shore,
//      then the world, a row of its pixels at a time, mirrored about the waterline;
//   3. the world: whole, or with the haze a row of its pixels at a time, each shifted;
//   4. the sparks (add), the sunset (mod) and the vignette (mul), the last two only while
//      their opacity is above 0;
//   5. the HUD, as it is: not through the camera.
//
// The reflections are drawn before the world, so the boat floats over them. The boat's own
// reflection: world row waterline-1-k lands on screen rows 2(waterline+k) and the one below,
// d = 2(waterline+k) - horizon units under the shore, with the opacity and the ripple of
// that depth, so it matches the scenery's reflection around it.
//
// A frame draws about ten quads with everything off, and about a thousand with the haze and
// the reflections on: 500 for the hazed scenery, 380 for the reflections, 180 for the hazed
// world. Each is a copy of a part of a texture, and nothing is drawn into the layers again.
//
// ==========================================================================================
// IN NEUTRINO
// ==========================================================================================
//
// camera::moved(style) turns the style of one piece into the style of that piece moved by
// the camera:
//
//   offset            the piece's own offset plus the camera's
//   tint              the piece's own tint times the camera's (modulate())
//   scale, rotation   the camera's
//   pivot             the camera's pivot minus the top-left of the piece's destination
//
// The last line is the whole trick. A layer_style's pivot is measured, in render units, from
// the top-left of the rectangle the piece is drawn onto: its destination. Every piece has a
// different destination, so each gets its own pivot, and all of them name the same point of
// the screen. That is why moved() needs a destination: even a layer drawn whole names one
// (.destination = screen).
//
// draw_band() draws rows of a scrolled layer as tutorial 09 draws a whole one, in two parts,
// with a band's fields named: the scroll, the rows taken, the row they land on, the shift.
// A piece's look (blend, opacity, tint, flip) comes in as a style, and draw_band() adds the
// source and the destination of each part before the camera moves it.
//
// A style given to draw_layer() replaces the layer's own. The blends declared on m_sparks,
// m_sunset and m_vignette are therefore not what combines them here: compose() passes them
// again. The declared blend still matters: it picks the layer's clear colour (opaque white
// for mod), and the default compositor would use it.
//
// Units. m_far, m_mid and m_near mirror the picture, so their source rectangles are in
// render units. m_world has a size of its own, so its source rows are in its own pixels
// (rect{0, row, world_w, 1}), while every destination is in render units (two rows of the
// screen per world row).
//
// Skipping. A layer at opacity 0 would still be combined by the default compositor (07);
// compose() leaves out the sunset and the vignette while their fader is at 0. A compositor
// of your own decides what is drawn at all.
//
// compose() is const: a compositor reads the scene's state and draws, and changes nothing.
// All the state moves in fixed_update(), at a fixed rate; render() and compose() only show
// it. That is also why the pause freezes the whole lake (11).
//
// ==========================================================================================
// TRY
// ==========================================================================================
//
// - Delete the pivot line in camera::moved() and press T: each piece shrinks (and, in a
//   spin, turns) about its own centre, and the picture falls apart into slats. T gives a TV
//   off and a spin in turn.
// - Turn on the haze (3) and the reflections (2), and press T: a thousand pieces move as one.
// - Draw the HUD through the camera, c.draw_layer(m_hud, cam.moved({.destination = screen})):
//   it shakes and spins with the picture.
// - Draw the sunset before the sparks: the fireflies keep their green in the orange light.
//

#include <neutrino/application.hh>
#include <neutrino/entry_point.hh>
#include <neutrino/input/action.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_transitions.hh>
#include <neutrino/video/painter.hh>

#include <night_lake.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <random>
#include <string_view>

namespace {
    using namespace night_lake;
    using neutrino::composition;
    using neutrino::layer_id;
    using neutrino::layer_style;

    constexpr int lake_h = screen_h - horizon;

    [[nodiscard]] color modulate(const color& a, const color& b) noexcept {
        const auto mul = [](std::uint8_t x, std::uint8_t y) {
            return static_cast <std::uint8_t>((static_cast <unsigned>(x) * y + 127u) / 255u);
        };
        return color{mul(a.r, b.r), mul(a.g, b.g), mul(a.b, b.b), mul(a.a, b.a)};
    }

    // ---------------------------------------------------------------------------------------
    // The effects. Each keeps its own state and moves it on in update(), called every step.
    // ---------------------------------------------------------------------------------------

    // The boat's voyage: Left and Right change its speed.
    struct voyage {
        static constexpr float max_speed = 90.0f;        // world pixels per second

        float speed{30.0f};                               // < 0: sailing left
        float sailed{0.0f};                               // world pixels

        void update(const neutrino::input_snapshot& in, float seconds) {
            if (in.held(neutrino::key::left)) {
                speed = std::max(-max_speed, speed - 90.0f * seconds);
            }
            if (in.held(neutrino::key::right)) {
                speed = std::min(max_speed, speed + 90.0f * seconds);
            }
            sailed += speed * seconds;
        }

        // How far a layer moving at @p factor of the world's speed has scrolled, in render
        // units (two per world pixel), wrapped: 0 <= result < screen_w.
        [[nodiscard]] int scroll(float factor) const {
            const int s = static_cast <int>(std::floor(sailed * 2.0f * factor));
            return ((s % screen_w) + screen_w) % screen_w;
        }

        [[nodiscard]] int direction() const {
            return speed < 0.0f ? -1 : 1;
        }
    };

    // A hit: the picture jumps about, less and less, and flashes red at first.
    struct hit {
        static constexpr float duration = 0.45f;
        static constexpr float flash = 0.18f;

        float left{0.0f};                                 // seconds of it left
        neutrino::point offset{};
        std::mt19937 rng{42};

        void start() {
            left = duration;
        }

        void update(float seconds) {
            left = std::max(0.0f, left - seconds);
            const float reach = 7.0f * left / duration;
            std::uniform_real_distribution <float> jump(-reach, reach);
            offset = neutrino::point{static_cast <int>(std::lround(jump(rng))), static_cast <int>(std::lround(jump(rng)))};
        }

        [[nodiscard]] color tint() const {
            return neutrino::colors::white.mix(hit_red, smooth((left - (duration - flash)) / flash));
        }
    };

    // A transition out and back in: an old TV switching off, then next time a spin.
    struct transition {
        static constexpr float out = 0.7f;
        static constexpr float hold = 0.25f;
        static constexpr float in = 0.7f;

        float time{-1.0f};                                // seconds into it; < 0: none
        bool spin{true};                                  // what the last one was

        void start() {
            if (time < 0.0f) {
                time = 0.0f;
                spin = !spin;
            }
        }

        void update(float seconds) {
            if (time >= 0.0f) {
                time += seconds;
                if (time >= out + hold + in) {
                    time = -1.0f;
                }
            }
        }

        // 0 when there is none; during one, 0 → 1, a pause at 1, then 1 → 0.
        [[nodiscard]] float progress() const {
            if (time < 0.0f) {
                return 0.0f;
            }
            if (time < out) {
                return smooth(time / out);
            }
            if (time < out + hold) {
                return 1.0f;
            }
            return 1.0f - smooth((time - out - hold) / in);
        }
    };

    // A layer that fades in and out through its opacity.
    struct fader {
        bool on{false};
        float level{0.0f};                                // the opacity, 0 → 1

        void update(float seconds) {
            const float step = 1.2f * seconds;
            level += std::clamp((on ? 1.0f : 0.0f) - level, -step, step);
        }
    };

    // Trails: the layer is darkened now and then instead of cleared (tutorial 07).
    struct trails {
        static constexpr float every = 0.06f;             // seconds
        static constexpr std::uint8_t alpha = 66;          // takes away about a quarter

        bool on{true};
        float faded_at{0.0f};

        // With the trails' layer @p id pushed: clears it, darkens it, or leaves it.
        void fade(layer_id id, float time) {
            if (!on || neutrino::needs_redraw(id)) {
                neutrino::clear();
                faded_at = time;
            } else if (time - faded_at >= every) {
                neutrino::draw_rect_fill(screen, color{0, 0, 0, alpha});
                faded_at = time;
            }
        }
    };

    // ---------------------------------------------------------------------------------------
    // Drawing pieces of layers through a camera
    // ---------------------------------------------------------------------------------------

    // What moves the whole picture in a frame: the hit's shake and flash, the transition's
    // scale and turn.
    struct camera {
        neutrino::point offset{};
        color tint{neutrino::colors::white};
        neutrino::layer_scale scale{};
        float rotation{0.0f};
        neutrino::point pivot{screen_w / 2, screen_h / 2};

        // @p s, a style that gives a piece of a layer and where it lands (source and
        // destination), moved by the camera (IN NEUTRINO). A style's pivot is measured from
        // its destination's corner, so each piece gets the camera's pivot from its own
        // corner: then the pieces turn and scale about the same point, as one picture.
        [[nodiscard]] layer_style moved(layer_style s) const {
            const rect& dest = s.destination.value();
            s.offset = neutrino::point{s.offset.x + offset.x, s.offset.y + offset.y};
            s.tint = modulate(s.tint, tint);
            s.scale = scale;
            s.rotation_degrees = rotation;
            s.pivot = neutrino::point{pivot.x - dest.x, pivot.y - dest.y};
            return s;
        }
    };

    [[nodiscard]] camera camera_of(const hit& h, const transition& t) {
        camera cam;
        cam.offset = h.offset;
        cam.tint = h.tint();
        const float p = t.progress();
        if (t.spin) {
            cam.scale = neutrino::layer_scale{1.0f - p};
            cam.rotation = 540.0f * p;
            cam.pivot = neutrino::point{screen_w / 2, 2 * (waterline - 12)}; // the boat's sail
        } else {
            const float collapse = std::min(p / 0.6f, 1.0f);
            const float shrink = std::clamp((p - 0.6f) / 0.4f, 0.0f, 1.0f);
            cam.scale = neutrino::layer_scale{1.0f - shrink, 1.0f - 0.994f * collapse};
        }
        return cam;
    }

    // Rows of a screen-sized layer, scrolled and wrapped as in tutorial 09.
    struct band {
        int scroll{0};       // the layer scrolled left by this, 0 <= scroll < screen_w
        int from_y{0};       // its rows from_y .. from_y + rows
        int rows{screen_h};
        int to_y{0};         // land on row to_y
        int shift{0};        // moved right by this
    };

    // Draws @p b of layer @p id in its two parts, each looking as @p look says (blend,
    // opacity, tint, flip), moved by @p cam.
    void draw_band(composition& c, layer_id id, const band& b, const camera& cam, layer_style look = {}) {
        const int right_part = screen_w - b.scroll;
        look.source = rect{b.scroll, b.from_y, right_part, b.rows};
        look.destination = rect{b.shift, b.to_y, right_part, b.rows};
        c.draw_layer(id, cam.moved(look));
        if (b.scroll > 0) {
            look.source = rect{0, b.from_y, b.scroll, b.rows};
            look.destination = rect{b.shift + right_part, b.to_y, b.scroll, b.rows};
            c.draw_layer(id, cam.moved(look));
        }
    }

    // How a reflection @p d units below the shore looks: flipped, fainter the deeper, bluer.
    [[nodiscard]] layer_style water_look(int d) {
        const float depth = static_cast <float>(d) / static_cast <float>(lake_h);
        return layer_style{.opacity = 0.45f - 0.3f * depth, .tint = water_tint, .flip = neutrino::flip_mode::vertical};
    }

    // Draws an on-demand layer that never changes: once, and again only if it was lost.
    void keep(layer_id id, void (*draw)()) {
        if (neutrino::needs_redraw(id)) {
            WITH_LAYER(id) {
                draw();
            }
        }
    }

    // ---------------------------------------------------------------------------------------
    // The pause overlay (tutorial 11)
    // ---------------------------------------------------------------------------------------

    class pause_scene final : public neutrino::base_scene {
        public:
            pause_scene()
                : m_veil(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
                set_compositor([this](composition& c) {
                    c.draw_layer(m_veil);
                    if (c.below().empty() || c.below().back() == nullptr) {
                        return;
                    }
                    const int lift = static_cast <int>(std::lround(4.0f * std::sin(m_time * 1.6f)));
                    const rect card{screen_w / 2 - 200, 82 + lift, 400, 225};
                    neutrino::draw_rect_fill(rect{card.x + 6, card.y + 8, card.w, card.h}, color{0, 0, 0, 120});
                    neutrino::draw_rect_fill(rect{card.x - 3, card.y - 3, card.w + 6, card.h + 6}, text_key);
                    neutrino::draw_texture(*c.below().back(), card);
                });
            }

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
            layer_id m_veil;
            bios_text m_font;
            float m_time{0.0f};
    };

    // ---------------------------------------------------------------------------------------
    // The lake
    // ---------------------------------------------------------------------------------------

    class lake_scene final : public neutrino::base_scene {
        public:
            lake_scene()
                : m_far(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_mid(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_near(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_world(declare_layer({.size = neutrino::dim{world_w, world_h}})),
                  m_sparks(declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                          .style = {.blend = neutrino::blend_mode::add}})),
                  m_sunset(declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                          .style = {.blend = neutrino::blend_mode::mod}})),
                  m_vignette(declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                            .style = {.blend = neutrino::blend_mode::mul}})),
                  m_hud(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
                m_vignette_fade.on = true;
                set_compositor([this](composition& c) { compose(c); });
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                const float seconds = dt.count();
                m_time += seconds;

                if (in.pressed(neutrino::key::num_1)) {
                    m_hit.start();
                }
                if (in.pressed(neutrino::key::num_2)) {
                    toggle(m_reflection);
                }
                if (in.pressed(neutrino::key::num_3)) {
                    toggle(m_haze);
                }
                if (in.pressed(neutrino::key::num_4)) {
                    toggle(m_trails.on);
                }
                if (in.pressed(neutrino::key::num_5)) {
                    toggle(m_sunset_fade.on);
                }
                if (in.pressed(neutrino::key::num_6)) {
                    toggle(m_vignette_fade.on);
                }
                if (in.pressed(neutrino::key::t)) {
                    m_transition.start();
                }
                if (in.pressed(neutrino::key::p)) {
                    neutrino::push_scene(std::make_unique <pause_scene>());
                }

                m_voyage.update(in, seconds);
                m_hit.update(seconds);
                m_transition.update(seconds);
                m_sunset_fade.update(seconds);
                m_vignette_fade.update(seconds);
            }

            void render() override {
                keep(m_far, draw_sky_and_lake);
                keep(m_mid, draw_mountains);
                keep(m_near, draw_hills);
                keep(m_sunset, draw_sunset);
                keep(m_vignette, draw_vignette);

                WITH_LAYER(m_world) {
                    draw_buoys(m_voyage.sailed, m_time);
                    draw_boat(world_w / 2, waterline + bob(m_time), m_voyage.direction());
                }
                WITH_LAYER(m_sparks) {
                    m_trails.fade(m_sparks, m_time);
                    draw_fireflies(m_flies, m_time);
                }
                if (m_hud_changed || neutrino::needs_redraw(m_hud)) {
                    WITH_LAYER(m_hud) {
                        neutrino::clear();
                        draw_hud();
                    }
                    m_hud_changed = false;
                }
            }

        private:
            void toggle(bool& flag) {
                flag = !flag;
                m_hud_changed = true;
            }

            // ---- the compositor: steps 1 to 5 of HOW THIS SCENE IS BUILT ----

            void compose(composition& c) const {
                const camera cam = camera_of(m_hit, m_transition);
                draw_scenery(c, cam);
                if (m_reflection) {
                    draw_scenery_reflection(c, cam);
                    draw_world_reflection(c, cam);
                }
                draw_world(c, cam);
                c.draw_layer(m_sparks, cam.moved({.blend = neutrino::blend_mode::add, .destination = screen}));
                if (m_sunset_fade.level > 0.0f) {
                    c.draw_layer(m_sunset, cam.moved({.blend = neutrino::blend_mode::mod,
                                                      .opacity = m_sunset_fade.level, .destination = screen}));
                }
                if (m_vignette_fade.level > 0.0f) {
                    c.draw_layer(m_vignette, cam.moved({.blend = neutrino::blend_mode::mul,
                                                        .opacity = m_vignette_fade.level, .destination = screen}));
                }
                c.draw_layer(m_hud);                        // as it is: it neither shakes nor turns
            }

            // The sky, the mountains and the hills, each at its own speed. With the haze on,
            // the mountains and the hills go in strips two units high, shifted by a sine.
            void draw_scenery(composition& c, const camera& cam) const {
                const int far = m_voyage.scroll(0.05f);
                const int mid = m_voyage.scroll(0.2f);
                const int near = m_voyage.scroll(0.5f);
                draw_band(c, m_far, {.scroll = far}, cam);
                if (!m_haze) {
                    draw_band(c, m_mid, {.scroll = mid, .rows = horizon}, cam);
                    draw_band(c, m_near, {.scroll = near, .rows = horizon}, cam);
                    return;
                }
                for (int y = 0; y < horizon; y += 2) {
                    const int shift = haze_shift(y);
                    draw_band(c, m_mid, {.scroll = mid, .from_y = y, .rows = 2, .to_y = y, .shift = shift}, cam);
                    draw_band(c, m_near, {.scroll = near, .from_y = y, .rows = 2, .to_y = y, .shift = shift}, cam);
                }
            }

            // The scenery upside down in the lake: the strip d units below the shore is the
            // strip as far above it, flipped, fainter with depth and rippling.
            void draw_scenery_reflection(composition& c, const camera& cam) const {
                const int far = m_voyage.scroll(0.05f);
                const int mid = m_voyage.scroll(0.2f);
                const int near = m_voyage.scroll(0.5f);
                for (int d = 0; d < lake_h; d += 2) {
                    const layer_style look = water_look(d);
                    const int from_y = horizon - d - 2;
                    const int shift = ripple(d);
                    draw_band(c, m_far, {.scroll = far, .from_y = from_y, .rows = 2, .to_y = horizon + d, .shift = shift}, cam, look);
                    draw_band(c, m_mid, {.scroll = mid, .from_y = from_y, .rows = 2, .to_y = horizon + d, .shift = shift}, cam, look);
                    draw_band(c, m_near, {.scroll = near, .from_y = from_y, .rows = 2, .to_y = horizon + d, .shift = shift}, cam, look);
                }
            }

            // The boat and the buoys mirrored about the water they float on, a row of world
            // pixels (two rows of the screen) at a time. The world layer has a size of its
            // own, so its source rows are in its own pixels.
            void draw_world_reflection(composition& c, const camera& cam) const {
                for (int row = 0; waterline + row < world_h; ++row) {
                    const int to_y = 2 * (waterline + row);
                    const int d = to_y - horizon;
                    layer_style look = water_look(d);
                    look.source = rect{0, waterline - 1 - row, world_w, 1};
                    look.destination = rect{ripple(d), to_y, screen_w, 2};
                    c.draw_layer(m_world, cam.moved(look));
                }
            }

            // The world layer stretched over the screen; with the haze on, a row of its pixels
            // at a time, each shifted.
            void draw_world(composition& c, const camera& cam) const {
                if (!m_haze) {
                    c.draw_layer(m_world, cam.moved({.destination = screen}));
                    return;
                }
                for (int row = 0; row < world_h; ++row) {
                    const int to_y = 2 * row;
                    c.draw_layer(m_world, cam.moved({.source = rect{0, row, world_w, 1},
                                                     .destination = rect{haze_shift(to_y), to_y, screen_w, 2}}));
                }
            }

            // How far the haze shifts row @p y sideways.
            [[nodiscard]] int haze_shift(int y) const {
                return static_cast <int>(std::lround(2.5f * std::sin(m_time * 6.0f + static_cast <float>(y) * 0.15f)));
            }

            // How far the ripples shift the reflection @p d units below the shore: the deeper,
            // the wider.
            [[nodiscard]] int ripple(int d) const {
                const float depth = static_cast <float>(d) / static_cast <float>(lake_h);
                const float swing = 0.5f + 3.5f * depth;
                return static_cast <int>(std::lround(swing * std::sin(m_time * 2.4f + static_cast <float>(d) * 0.25f)));
            }

            // ---- the HUD: the keys, a toggle bright when it is on ----

            void draw_hud() const {
                neutrino::draw_rect_fill(rect{0, screen_h - 26, screen_w, 26}, color{0, 0, 0, 150});
                struct item {
                    std::string_view text;
                    const bool* on;                         // null: an action, not a toggle
                };
                const std::array <item, 6> first{{{"1 HIT", nullptr}, {"2 REFLECTION", &m_reflection},
                                                  {"3 HAZE", &m_haze}, {"4 TRAILS", &m_trails.on},
                                                  {"5 SUNSET", &m_sunset_fade.on}, {"6 VIGNETTE", &m_vignette_fade.on}}};
                const std::array <item, 4> second{{{"T TRANSITION", nullptr}, {"P PAUSE", nullptr},
                                                   {"LEFT/RIGHT SAIL", nullptr}, {"ESC QUIT", nullptr}}};
                // A row of items two characters apart, centred: measure() gives the row's
                // width, and each draw_text() returns where its item went.
                const auto line = [this](int y, const auto& items) {
                    constexpr int gap = 16;
                    int width = -gap;
                    for (const auto& it : items) {
                        width += neutrino::measure(it.text, m_font).width + gap;
                    }
                    int x = (screen_w - width) / 2;
                    for (const auto& it : items) {
                        const color c = it.on == nullptr ? text_key : (*it.on ? text_on : text_off);
                        x += neutrino::draw_text(point{x, y}, it.text, m_font, {.color = c}).w + gap;
                    }
                };
                line(screen_h - 23, first);
                line(screen_h - 12, second);
            }

            layer_id m_far;          // the sky and the lake
            layer_id m_mid;          // the mountains
            layer_id m_near;         // the hills
            layer_id m_world;        // the boat and the buoys, 320x180
            layer_id m_sparks;       // the fireflies and their trails, added
            layer_id m_sunset;       // mod
            layer_id m_vignette;     // mul
            layer_id m_hud;
            bios_text m_font;        // the HUD's text

            fireflies m_flies{make_fireflies()};
            float m_time{0.0f};
            voyage m_voyage;
            hit m_hit;
            transition m_transition;
            trails m_trails;
            fader m_sunset_fade;
            fader m_vignette_fade;
            bool m_reflection{true};
            bool m_haze{false};
            bool m_hud_changed{true};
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
                cfg.title = "Neutrino Drawing Tutorial 12 - The Night Lake";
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
