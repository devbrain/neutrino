---
title: Effects
description: Recipes for a screen shake that leaves the HUD still, a hit flash, darkness with lights, fading trails, additive sparks, a glowing laser beam, a CPU fire effect and a 3-D starfield, each with its scene's code.
---

# Effects

These recipes make a game feel alive: the screen jolts on a hit, the level goes dark round a torch, a ball leaves a glowing tail. Several of them change how a [layer](../concepts/drawing/layers.md) is combined, through `style_of(id)`, rather than what is drawn into it; others keep a layer's picture between frames, draw with the `add` [blend mode](../concepts/drawing/colour-and-blending.md), write pixels on the CPU or project points in 3-D. Read [The painter](../concepts/drawing/painter.md) and [Layers](../concepts/drawing/layers.md) first. Each recipe is a whole program, a card of the How-to launcher, `neutrino_howto`. Where a recipe's code is called by the game — a hit on the boss, a capsule caught — its program calls it when Space is pressed, and the sparks' program throws bursts of its own as well as at a click; those lines are marked "the demo" in the code.

| Recipe | What you get | Tools |
|---|---|---|
| [Shake the world, not the HUD](#shake-the-world-not-the-hud) | a world that jolts on hits and settles, under a still HUD | a layer's `offset`, a trauma value |
| [Flash the screen on a hit](#flash-the-screen-on-a-hit) | a white flash and a red tint that fade | a layer's `tint`, an `add` layer's `opacity` |
| [Darken the level round a few lights](#darken-the-level-round-a-few-lights) | darkness with pools of light, lifting at its end | a `mul` layer, `draw_geometry` with `add` |
| [Leave a fading trail](#leave-a-fading-trail) | a ball that leaves a glowing tail | an on-demand `add` layer, `line_params` |
| [Throw sparks that glow](#throw-sparks-that-glow) | bursts that grow brighter where they overlap | particles drawn with `blend_mode::add` |
| [Draw a laser beam that pulses](#draw-a-laser-beam-that-pulses) | a beam with a hot core and a throbbing glow | `line_params::width_gradient`, a triangle wave |
| [Burn a fire on the CPU](#burn-a-fire-on-the-cpu) | the demo-scene fire behind a title | an `indexed_canvas`, `WITH_PIXELS`, `palette_builder` |
| [Fly through a starfield](#fly-through-a-starfield) | stars rushing out of the screen | a perspective division, `draw_line` |

Every scene here runs on a 640 × 360 screen. The programs share `tutorials/howto/effects/stage.hh`: `screen` is `neutrino::rect{0, 0, 640, 360}`, `screen_w` and `screen_h` its size, `sky` the sky's colour, and `draw_stage()` draws the sky, the ground, four crates and a sun with `draw_rect_fill`, `draw_rect` and `draw_circle_fill`. Each scene's `fixed_update()` starts by popping the scene on Escape, which takes the program back to the cards; the code below leaves those lines out.

---

## Shake the world, not the HUD

![The stage shaken a few pixels down and to the left: a strip of plain sky shows past the right end of the ground, while the trauma bar at the top left, almost full, stays in place.](/img/howto/effects/shake.png)

**The problem.** A hit or an explosion should jolt the screen, hard at first and then less, while the score and the health bar stay readable.

**The idea.** Put the world on one layer and the HUD on another, and move only the world's layer, through `style_of(m_world).offset`. Nothing is drawn differently: the compositor moves the finished layer when it combines the scene's layers.

- **Trauma.** Hits add to a value between 0 and 1 that drains at a steady rate. The shake is *trauma squared*, so a small hit barely moves the screen and a big one throws it about, and several small hits add up to a big one.
- **Smooth noise.** Two sines at unrelated rates give an offset that wanders smoothly, its pattern repeating only every few seconds, where a new random number at every step would buzz.
- **No black edges.** A moved layer uncovers what is below it. The base layer, where drawing with no layer pushed goes, never moves: fill it with the sky's colour and the uncovered strip looks like more sky.

**The code.**

```cpp
class shake_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards
            const float seconds = dt.count();
            m_time += seconds;
            if (in.pressed(neutrino::key::space)) {
                hit(0.5f);               // the demo: Space is a hit
            }
            m_trauma = std::max(0.0f, m_trauma - 0.8f * seconds);   // calms down
            const float shake = m_trauma * m_trauma;                // a small hit barely moves
            style_of(m_world).offset = neutrino::render_delta{max_offset * shake * noise(m_time, 0.0f),
                                                              max_offset * shake * noise(m_time, 3.7f)};
        }

        void render() override {
            // The base layer does not move: where the shaken world uncovers it, it shows
            // the world's own sky colour instead of black.
            neutrino::draw_rect_fill(screen, sky);
            WITH_LAYER(m_world) {
                draw_stage();
            }
            WITH_LAYER(m_hud) {
                neutrino::draw_rect_fill(neutrino::rect{16, 16, 204, 20}, neutrino::color{0, 0, 0, 160});
                neutrino::draw_rect_fill(neutrino::rect{18, 18, static_cast <int>(200 * m_trauma), 16},
                                         neutrino::colors::orange_red);
                neutrino::draw_text(neutrino::point{230, 18}, "TRAUMA", m_font);
            }
        }

        // A hit of 0.5 shakes hard; small ones add up.
        void hit(float amount) {
            m_trauma = std::min(1.0f, m_trauma + amount);
        }

    private:
        static constexpr float max_offset = 12.0f;   // render units, at trauma 1

        // Smooth noise in -1..1: two sines at unrelated rates; the pattern repeats every 2π s.
        [[nodiscard]] static float noise(float t, float seed) {
            return 0.6f * std::sin(43.0f * t + seed) + 0.4f * std::sin(67.0f * t + 2.0f * seed);
        }

        neutrino::layer_id m_world = declare_layer();
        neutrino::layer_id m_hud = declare_layer();
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        float m_trauma = 0.0f;
        float m_time = 0.0f;
};
```

The full source is `tutorials/howto/effects/shake.cc`; `neutrino_howto 51` opens it, and Escape goes back to the cards.

**Notes.**

- The offset is set in `fixed_update()`, so the shake runs at the simulation's rate on every machine, and stands still while the scene is paused.
- `offset` is a `render_delta`, in floats: the layer moves by fractions of a unit too, so the shake settles smoothly. Round the two values for pixel art that must keep to whole pixels. For a rotational shake as well, set `style_of(m_world).rotation_degrees` from a third noise, a degree or two at most.
- A world with detailed edges shows the plain strip. Draw the world a little larger than the screen, or scale its layer up about its centre by at least 1 + 2 × `max_offset` / the screen's height (`style_of(m_world).scale = 1.07f` for 12 units on a 360-unit screen), so the edge never comes into view.
- A HUD that must shake too goes on the world's layer, or gets the same offset. [Drawing tutorial, part 8](../tutorial/drawing/08-shake-and-transitions.md) shakes with random jumps and flashes red at the same time.

---

## Flash the screen on a hit

![The stage and the boss washed pale pink by a white flash over the full red tint; the boss's energy bar at the top left, three hits down, is still deep red.](/img/howto/effects/flash.png)

**The problem.** In Krypton Egg's boss fight, every hit on the boss flashes the screen white for an instant, and leaves it red, a little redder for each hit, until it calms down.

**The idea.** Two different tools, because they do opposite things:

- **Red is a tint.** A layer's `tint` *multiplies* its colour, channel by channel. White changes nothing; `{255, 80, 80}` keeps the red and cuts green and blue to under a third, so the picture turns red. A tint can only darken: it can never make anything brighter, so it can never move a picture toward white.
- **White is added light.** A layer combined with `blend_mode::add` adds its colour to what is below. A layer holding a white rectangle, at opacity *o*, adds *o* to every channel: the picture brightens toward white, and its shapes still show. The rectangle is drawn once into an on-demand layer; the flash is only the layer's opacity, which fades colour as well as alpha.

The HUD is declared after the flash, so it stays as it is.

**The code.** `draw_boss()`, a purple disc with two eyes, is left out.

```cpp
class flash_scene final : public neutrino::base_scene {
    public:
        // Called by the game when the ball strikes the boss.
        void hit() {
            m_white = 1.0f;                              // a white flash at once...
            m_red = std::min(1.0f, m_red + 0.5f);        // ...and red that builds up
            m_energy = std::max(0, m_energy - 1);
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards
            if (in.pressed(neutrino::key::space)) {
                hit();                   // the demo: Space is the ball striking the boss
            }
            const float seconds = dt.count();
            m_white = std::max(0.0f, m_white - seconds / 0.15f);   // gone in 0.15 s
            m_red = std::max(0.0f, m_red - seconds / 2.0f);        // slower

            style_of(m_world).tint = neutrino::colors::white.mix(hurt_red, m_red);
            style_of(m_flash).opacity = 0.8f * m_white;
        }

        void render() override {
            WITH_LAYER(m_world) {
                draw_stage();
                draw_boss();
            }
            if (neutrino::needs_redraw(m_flash)) {
                WITH_LAYER(m_flash) {
                    neutrino::draw_rect_fill(screen, neutrino::colors::white);   // drawn once
                }
            }
            WITH_LAYER(m_hud) {
                neutrino::draw_text(neutrino::point{16, 16}, "BOSS", m_font);
                neutrino::draw_rect_fill(neutrino::rect{60, 16, 10 * max_energy + 4, 16}, neutrino::colors::black);
                neutrino::draw_rect_fill(neutrino::rect{62, 18, 10 * m_energy, 12}, neutrino::colors::firebrick);
            }
        }

    private:
        static constexpr neutrino::color hurt_red{255, 80, 80};
        static constexpr int max_energy = 20;

        neutrino::layer_id m_world = declare_layer();
        neutrino::layer_id m_flash = declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                                    .style = {.blend = neutrino::blend_mode::add,
                                                              .opacity = 0.0f}});
        neutrino::layer_id m_hud = declare_layer();
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        float m_white = 0.0f;
        float m_red = 0.0f;
        int m_energy = max_energy;
};
```

The full source is `tutorials/howto/effects/flash.cc`; `neutrino_howto 52` opens it, and Escape goes back to the cards.

**Notes.**

- The flash layer's own `tint` colours the flash: `style_of(m_flash).tint = neutrino::colors::red` adds red light instead of white, for "red added" rather than "everything else taken away".
- A layer at opacity 0 is still combined, at the cost of one quad. A game with many idle effect layers can leave them out with a compositor of its own ([The compositor](../concepts/drawing/compositor.md)).
- To flash one sprite rather than the screen, draw it a second time with `set_draw_blend_mode(neutrino::blend_mode::add)` inside `WITH_STATE()`: it doubles its own brightness. A pure white silhouette needs a white copy of its picture, made when the game loads it.
- Keep flashes short and not too frequent: fast full-screen flashing is a hazard for players with photosensitive epilepsy. Offer a setting that turns them down.

---

## Darken the level round a few lights

![The stage in deep blue darkness, with a pool of torchlight round the sun and the crate beside it, a blue lamp on the left and a blue-green one on the right; the word DARKNESS stays bright gold at the top left.](/img/howto/effects/darkness.png)

**The problem.** Krypton Egg's darkness bonus turns the level dark for a while and brightens it back over its last ticks. A torch that the player carries, and a few lamps, should cut pools of light out of the dark.

**The idea.** A layer combined with `blend_mode::mul` multiplies what is below it by its own colour: white leaves the picture as it is, dark blue darkens it. So the darkness is a layer above the world, filled with a dark colour, with the lights drawn into it as brighter patches.

- **Lights add up.** Inside the darkness layer, each light is drawn with the `add` blend, so two pools that overlap are brighter together, up to white, where the world shows as it is.
- **A soft pool** is a fan of triangles from `draw_geometry`: the light's colour in the middle, and alpha 0 at the rim. `add` multiplies a colour by its alpha before adding it, so the light falls off evenly to nothing.
- **Lifting the dark** is the layer's opacity. A `mul` layer's opacity fades it toward "multiply by 1", no change, so opacity 1 is full darkness and 0 is none: the last second of the bonus brightens back without drawing anything differently.
- **The HUD stays bright**: it is declared after the darkness, and a layer acts only on the layers below it.

**The code.**

```cpp
// Adds a pool of light round @p centre: @p c in the middle, nothing at @p radius.
void draw_light(neutrino::render_pos centre, float radius, neutrino::color c) {
    constexpr int sides = 32;
    const neutrino::color rim{c.r, c.g, c.b, 0};   // add multiplies by alpha: nothing
    std::array <neutrino::vertex, 3 * sides> fan;
    for (std::size_t i = 0; i < sides; ++i) {
        const float a0 = 6.2831853f * static_cast <float>(i) / sides;
        const float a1 = 6.2831853f * static_cast <float>(i + 1) / sides;
        fan[3 * i] = {.position = centre, .color = c};
        fan[3 * i + 1] = {.position = {centre.x + radius * std::cos(a0), centre.y + radius * std::sin(a0)},
                          .color = rim};
        fan[3 * i + 2] = {.position = {centre.x + radius * std::cos(a1), centre.y + radius * std::sin(a1)},
                          .color = rim};
    }
    neutrino::draw_geometry(fan);
}

class darkness_scene final : public neutrino::base_scene {
    public:
        // Called by the game when the paddle catches the darkness capsule.
        void start_darkness() {
            m_dark_left = dark_time;
        }

        // The demo: the capsule is caught as the scene opens, and again at each Space.
        void on_enter() override {
            start_darkness();
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards
            if (in.pressed(neutrino::key::space)) {
                start_darkness();        // the demo
            }
            const float seconds = dt.count();
            m_time += seconds;
            m_dark_left = std::max(0.0f, m_dark_left - seconds);
            // Full darkness until the last second, then it brightens back.
            style_of(m_dark).opacity = std::min(1.0f, m_dark_left / 1.0f);
        }

        void render() override {
            WITH_LAYER(m_world) {
                draw_stage();
            }
            WITH_LAYER(m_dark) {
                neutrino::draw_rect_fill(screen, neutrino::color{25, 25, 55});   // the dark
                WITH_STATE() {
                    neutrino::set_draw_blend_mode(neutrino::blend_mode::add);   // lights add up
                    const float flicker = 1.0f + 0.06f * std::sin(31.0f * m_time);
                    draw_light(torch(), 140.0f * flicker, neutrino::color{255, 210, 150});
                    draw_light(neutrino::render_pos{100.0f, 200.0f}, 90.0f, neutrino::color{120, 180, 255});
                    draw_light(neutrino::render_pos{560.0f, 200.0f}, 90.0f, neutrino::color{120, 255, 160});
                }
            }
            WITH_LAYER(m_hud) {
                neutrino::draw_text(neutrino::point{16, 16}, "DARKNESS", m_font, {.color = neutrino::colors::gold});
            }
        }

    private:
        static constexpr float dark_time = 4.0f;   // seconds

        // The torch the player carries, wandering over the stage.
        [[nodiscard]] neutrino::render_pos torch() const {
            return {320.0f + 180.0f * std::sin(0.7f * m_time), 230.0f + 30.0f * std::sin(1.3f * m_time)};
        }

        neutrino::layer_id m_world = declare_layer();
        neutrino::layer_id m_dark = declare_layer({.style = {.blend = neutrino::blend_mode::mul}});
        neutrino::layer_id m_hud = declare_layer();
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        float m_time = 0.0f;
        float m_dark_left = 0.0f;
};
```

The full source is `tutorials/howto/effects/darkness.cc`; `neutrino_howto 53` opens it, and Escape goes back to the cards.

**Notes.**

- The darkness layer is every-frame because its lights move. Lights that stand still can go on an on-demand layer, drawn once.
- `mul` can only darken, so a light here at most shows the world as it is. Light that should glow *beyond* the picture — a bright halo round a lamp — goes on a second layer above, combined with `add`.
- A coloured fill gives a mood: dark blue for night, dark red for an alarm. The [Drawing tutorial, part 12](../tutorial/drawing/12-night-lake.md) lights a night lake with a vignette and lamps.
- A layer is isolated: a `mul` layer darkens the layers below it in its own scene, never the scenes below. An overlay that must dim the game draws a translucent rectangle instead (see [Screens and transitions](./screens-and-transitions.md#show-a-pause-screen-over-the-frozen-game)).

---

## Leave a fading trail

![A dark blue grid with a ball at the top right; behind it an orange tail curves down to the bottom, where the ball bounced, and back up, growing fainter toward its far end.](/img/howto/effects/trail.png)

**The problem.** A fast ball should leave a glowing tail that fades behind it. brix's aurora background shows the usual mistake: its trails never appear, because the whole picture is cleared every frame.

**The idea.** An every-frame layer is cleared at its first push in each frame, so it can hold no history. A trail needs a layer that keeps its picture: `redraw_mode::on_demand`, which is never cleared unless you call `clear()`.

- **Add the new part** of the trail each frame: a wide line from where the ball was last drawn to where it is now, so the tail has no gaps however far the ball moved between two frames.
- **Fade the old part** by drawing translucent black over the whole layer, in big steps now and then. Colour channels are 8-bit, and a small fade every frame stops short of black: dimming a value of 20 by 2% rounds back to 20, and a grey haze stays for ever.
- **Combine the layer with `add`.** The fades turn the old trail into opaque black, and added black adds nothing, so the background shows through. With the default `blend`, the trail layer would cover the background with a black sheet.

**The code.** The background layer, a dark grid drawn once, is left out of `render()`.

```cpp
class trail_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards
            const float seconds = dt.count();
            m_time += seconds;
            m_ball.x += m_vx * seconds;
            m_ball.y += m_vy * seconds;
            m_vy += 400.0f * seconds;                                   // gravity
            if (m_ball.y > screen_h - ball_radius && m_vy > 0.0f) {
                m_vy = -480.0f;                                         // up again, as high
            }
            if ((m_ball.x < ball_radius && m_vx < 0.0f) || (m_ball.x > screen_w - ball_radius && m_vx > 0.0f)) {
                m_vx = -m_vx;
            }
        }

        void render() override {
            // ... the background, into m_back when needs_redraw(m_back) ...
            WITH_LAYER(m_trail) {
                if (neutrino::needs_redraw(m_trail)) {
                    neutrino::clear();                  // nothing kept: start again
                    m_drawn_to = m_ball;
                    m_faded_at = m_time;
                } else {
                    // Fade what is there: one big step per fade_every of simulated time, however
                    // many frames that took, as 8-bit colour would stop small steps short of black.
                    for (; m_time - m_faded_at >= fade_every; m_faded_at += fade_every) {
                        neutrino::draw_rect_fill(screen, neutrino::color{0, 0, 0, fade_alpha});
                    }
                }
                // The way the ball went since the last frame: no gaps at any frame rate.
                neutrino::draw_line(m_drawn_to, m_ball, m_stroke);
                m_drawn_to = m_ball;
            }
            WITH_LAYER(m_front) {
                neutrino::draw_circle_fill(m_ball, ball_radius, neutrino::colors::light_yellow);
            }
        }

    private:
        static constexpr float ball_radius = 7.0f;
        static constexpr float fade_every = 0.05f;       // seconds
        static constexpr std::uint8_t fade_alpha = 50;   // takes away a fifth

        neutrino::layer_id m_back = declare_layer({.redraw = neutrino::redraw_mode::on_demand});
        neutrino::layer_id m_trail = declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                                    .style = {.blend = neutrino::blend_mode::add}});
        neutrino::layer_id m_front = declare_layer();
        neutrino::line_params m_stroke{.width = 2.0f * ball_radius,
                                       .width_gradient = {neutrino::color{255, 120, 40}},
                                       .ends = neutrino::line_end::round};
        neutrino::render_pos m_ball{60.0f, 60.0f};
        neutrino::render_pos m_drawn_to{60.0f, 60.0f};
        float m_vx = 260.0f;
        float m_vy = 0.0f;
        float m_time = 0.0f;
        float m_faded_at = 0.0f;
};
```

The full source is `tutorials/howto/effects/trail.cc`; `neutrino_howto 54` opens it, and Escape goes back to the cards.

**Notes.**

- `m_drawn_to` and `m_faded_at` describe what the layer holds, so `render()` keeps them up to date; the ball itself moves only in `fixed_update()`.
- The fade follows the simulation's clock, `m_time`: each `fade_every` of simulated time adds one fade, however many frames it took, so a trail is as long at 30 frames a second as at 144. A frame that comes late draws the fades it missed.
- `needs_redraw(m_trail)` is true in the first frame and whenever the layer lost its picture (a resize, a device reset): the trail starts again.
- Because the layer is added, a trail can only brighten what is below it. It suits light — sparks, comets, magic — and not a dark smear on a bright background.
- [Drawing tutorial, part 7](../tutorial/drawing/07-blend-modes.md) works through the arithmetic of the fade with firefly trails.

---

## Throw sparks that glow

![Two bursts of sparks on a dark background: a fresh one, white-hot and dense, at the left, and an older one spread wide over the right, its last sparks faint, orange and red.](/img/howto/effects/sparks.png)

**The problem.** A hit, a breaking brick or a firework throws a burst of sparks that fly, fall and fade, and glow where many of them cross, as Krypton Egg's hit sparks do.

**The idea.** The sparks are plain game data — a position, a velocity, an age — moved in `fixed_update()` and drawn in `render()`. Each is a short streak along its way, its colour going from white-hot to orange to a dark ember red as it ages, its alpha to 0. Drawn with the `add` blend, overlapping sparks add their light: the dense heart of a burst burns white while its stragglers glow dim.

The blend is set inside `WITH_STATE()`, so it is back to `blend` when the block ends and the next draws are not added by mistake.

**The code.** A click throws a burst where the pointer is; the demo throws one of its own every 0.8 s, somewhere in the sky.

```cpp
class sparks_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards
            const float seconds = dt.count();
            if (in.pressed(neutrino::mouse_button::left) && in.pointer().on_screen) {
                burst(in.pointer().render);
            }
            // The demo: a burst of its own every demo_every, somewhere in the sky.
            m_demo_time += seconds;
            if (m_demo_time >= demo_every) {
                m_demo_time -= demo_every;
                burst(neutrino::render_pos{m_dice.between(120.0f, 520.0f), m_dice.between(80.0f, 180.0f)});
            }
            for (spark& s : m_sparks) {
                s.pos.x += s.vx * seconds;
                s.pos.y += s.vy * seconds;
                s.vy += 300.0f * seconds;          // gravity
                s.vx *= 1.0f - 1.5f * seconds;     // air drag
                s.age += seconds;
            }
            std::erase_if(m_sparks, [](const spark& s) { return s.age >= s.life; });
        }

        void render() override {
            WITH_LAYER(m_world) {
                neutrino::draw_rect_fill(screen, neutrino::color{30, 30, 46});
                neutrino::draw_rect_fill(neutrino::rect{0, 300, screen_w, 60}, neutrino::color{50, 50, 70});
                WITH_STATE() {
                    neutrino::set_draw_blend_mode(neutrino::blend_mode::add);   // overlaps glow
                    for (const spark& s : m_sparks) {
                        draw_spark(s);
                    }
                }
            }
        }

    private:
        struct spark {
            neutrino::render_pos pos;
            float vx;
            float vy;
            float age;
            float life;
        };

        static constexpr float demo_every = 0.8f;   // seconds

        void burst(neutrino::render_pos at) {
            for (int i = 0; i < 150; ++i) {
                const float angle = m_dice.between(0.0f, 6.2831853f);
                const float speed = m_dice.between(40.0f, 320.0f);
                m_sparks.push_back({at, speed * std::cos(angle), speed * std::sin(angle) - 80.0f,
                                    0.0f, m_dice.between(0.4f, 1.2f)});
            }
        }

        // A streak along the spark's way, white-hot when young, red when old.
        static void draw_spark(const spark& s) {
            const float t = s.age / s.life;                          // 0 new .. 1 gone
            const neutrino::color hot = t < 0.3f
                                            ? hot_white.mix(orange, t / 0.3f)
                                            : orange.mix(ember, (t - 0.3f) / 0.7f);
            const neutrino::color c{hot.r, hot.g, hot.b, static_cast <std::uint8_t>(255.0f * (1.0f - t))};
            const neutrino::render_pos tail{s.pos.x - s.vx * 0.04f, s.pos.y - s.vy * 0.04f};
            neutrino::draw_line(tail, s.pos, c);
        }

        static constexpr neutrino::color hot_white{255, 250, 220};
        static constexpr neutrino::color orange{255, 150, 40};
        static constexpr neutrino::color ember{140, 20, 0};

        neutrino::layer_id m_world = declare_layer();
        std::vector <spark> m_sparks;
        neutrino::random_generator m_dice{7};
        float m_demo_time = 0.0f;
};
```

The full source is `tutorials/howto/effects/sparks.cc`; `neutrino_howto 55` opens it, and Escape goes back to the cards.

**Notes.**

- A `random_generator` with a fixed seed throws the same bursts in every run, which makes a replay or a bug report repeatable. `neutrino::random::between(...)` is the quick form when that does not matter.
- A few hundred short lines a frame are cheap. A spark can also be a picture, a soft dot from an atlas: `draw_picture(s.pos, m_glow, {.pivot = neutrino::anchor::centre, .tint = c})`. Consecutive draws from one atlas with one blend are merged into one GPU call.
- `add` brightens only, so sparks vanish against white. Over a bright scene, draw them with the default `blend`, or give each a dark outline.
- Sparks on a layer of their own, combined with `add`, glow over the whole world below; drawn into the world's layer, as here, they glow over what was drawn before them in that layer.

---

## Draw a laser beam that pulses

![Two laser beams across a dark room between two grey posts: a red one straight across and a blue one slanting up, each a thin bright core inside a soft coloured glow.](/img/howto/effects/laser.png)

**The problem.** brix's lasers are beams with a bright core and a glow that fades out to their sides, and the glow throbs.

**The idea.** One wide line does it: `line_params` gives a width and a `width_gradient`, colours spread evenly from the line's left edge to its right. Make it transparent at both edges, more and more opaque toward the middle, and near-white at the core: a glow profile across the beam. Its brightness follows a *triangle wave*, a value that climbs steadily from 0 to 1 and falls back, over and over, so the pulse is even, with sharp turns at the top and bottom; a sine would linger at both ends. Drawn with `add`, the beam lights the dark behind it.

**The code.**

```cpp
// 0 at the start of each period, 1 in its middle, 0 at its end.
[[nodiscard]] float triangle_wave(float t, float period) {
    const float phase = std::fmod(t / period, 1.0f);
    return 1.0f - std::abs(2.0f * phase - 1.0f);
}

class laser_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards
            m_time += dt.count();
        }

        void render() override {
            WITH_LAYER(m_world) {
                neutrino::draw_rect_fill(screen, neutrino::color{16, 18, 30});
                neutrino::draw_rect_fill(neutrino::rect{40, 80, 24, 200}, neutrino::colors::dim_gray);
                neutrino::draw_rect_fill(neutrino::rect{576, 80, 24, 200}, neutrino::colors::dim_gray);
                const float pulse = 0.5f + 0.5f * triangle_wave(m_time, 0.4f);
                WITH_STATE() {
                    neutrino::set_draw_blend_mode(neutrino::blend_mode::add);
                    draw_beam(neutrino::point{64, 120}, neutrino::point{575, 120}, neutrino::colors::red, pulse);
                    draw_beam(neutrino::point{64, 240}, neutrino::point{575, 180}, neutrino::colors::deep_sky_blue,
                              0.5f + 0.5f * triangle_wave(m_time + 0.2f, 0.4f));
                }
            }
        }

    private:
        // A beam: a hot core with a glow either side whose brightness pulses.
        static void draw_beam(neutrino::point from, neutrino::point to, neutrino::color glow, float pulse) {
            const auto faded = [&](float alpha) {
                return neutrino::color{glow.r, glow.g, glow.b, static_cast <std::uint8_t>(alpha * pulse)};
            };
            const neutrino::line_params beam{
                .width = 15.0f,
                .width_gradient = {faded(0), faded(50), faded(120), faded(220), neutrino::color{255, 240, 240},
                                   faded(220), faded(120), faded(50), faded(0)},
                .ends = neutrino::line_end::round};
            neutrino::draw_line(from, to, beam);
        }

        neutrino::layer_id m_world = declare_layer();
        float m_time = 0.0f;
};
```

The full source is `tutorials/howto/effects/laser.cc`; `neutrino_howto 56` opens it, and Escape goes back to the cards.

**Notes.**

- The beam is one draw: all its triangles reach the renderer together.
- A beam that fades out along its length takes a `length_gradient` as well; the two gradients multiply.
- A bent beam is the same `line_params` along a curve: `neutrino::draw_polyline(neutrino::cubic_bezier(a, c0, c1, b), beam)`, from `a` to `b` pulled toward `c0` and `c1`, all `render_pos` ([Shapes and lines](../concepts/drawing/shapes-and-lines.md)).
- The pulse is computed in `render()` from `m_time`, which only `fixed_update()` advances: a paused scene's beams stop throbbing.

---

## Burn a fire on the CPU

![Flames in red, orange and yellow rise from the bottom of the screen and fade through dark red to black at its top, behind the words PRESS FIRE in large white letters.](/img/howto/effects/fire.png)

**The problem.** Krypton Egg's front end burns the classic demo-scene fire behind its menu: every pixel computed on the CPU from the pixels below it, every frame. brix's pause screen does a plasma the same way.

**The idea.** Keep the fire's heat on the CPU in an `indexed_canvas` ([The canvas and palettes](../concepts/drawing/canvas.md)): a picture whose pixels are palette entries, a byte each. A cell's entry is its heat, 0 to 255, and the canvas's palette turns heat into colour when it is shown.

- **The rule.** Each step, the bottom row gets new random heat; every other cell becomes the average of the cells below it, a little cooler. Heat rises, spreads and dies away.
- **Low resolution.** The fire is 160 × 90 cells, a quarter of the screen each way, stretched over it. Every cell is computed at every step and uploaded at most once a frame, so the cost grows with the cell count: 14 400 cells is nothing, a 1280 × 720 fire is 64 times as much. The fire is blurry by nature, so the low resolution does not show. A canvas is shown with each cell a sharp block; to smooth the stretch, it is presented into a target texture of its own size, filtered linearly, and that texture is drawn stretched.
- **Simulate in `fixed_update()`, show in `render()`.** The fire advances in the canvas's own pixels at the fixed step rate on every machine; `present()` uploads them at most once per drawn frame, however many steps ran, and only when a step changed them since.
- **`WITH_PIXELS`** locks the canvas's pixels to write in place, until its block ends. Rows may be padded, so write through `row(y)`. The palette is a `palette_builder` ramp through four colours, black, red, yellow and white: the loop writes only heat, never a colour.

**The code.**

```cpp
// Heat 0-255 as colour: black, then red, yellow and white as it gets hotter.
[[nodiscard]] neutrino::palette fire_palette() {
    neutrino::palette_builder b(256);
    b.ramp({{0, neutrino::colors::black}, {102, neutrino::colors::red}, {204, neutrino::colors::yellow},
            {255, neutrino::colors::white}});
    return std::move(b).build();
}

class fire_scene final : public neutrino::base_scene {
    public:
        fire_scene() {
            if (m_smooth) {
                m_smooth->set_filter(neutrino::texture_filter::linear);
                m_smooth->on_lost([](neutrino::texture&) {});   // drawn again every frame
            }
        }

        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards
            WITH_PIXELS(m_fire, heat) {   // a cell's palette entry is its heat
                // New heat along the bottom row...
                for (std::uint8_t& h : heat.row(fire_h - 1)) {
                    h = m_dice.chance(0.5f) ? 255 : 0;
                }
                // ...rises: each cell is the average of the cells below it, a little cooler.
                for (int y = 0; y < fire_h - 1; ++y) {
                    const std::span <std::uint8_t> row = heat.row(y);
                    const std::span <const std::uint8_t> below = heat.row(y + 1);
                    const std::span <const std::uint8_t> two_below = heat.row(std::min(y + 2, fire_h - 1));
                    for (std::size_t x = 0; x < row.size(); ++x) {
                        const std::size_t left = x > 0 ? x - 1 : x;
                        const std::size_t right = x + 1 < row.size() ? x + 1 : x;
                        const int sum = below[left] + below[x] + below[right] + two_below[x];
                        row[x] = static_cast <std::uint8_t>(std::max(0, sum - 6) / 4);
                    }
                }
            }
        }

        void render() override {
            if (!m_smooth) {
                return;   // no texture: the driver refused it
            }
            WITH_TARGET(*m_smooth) {
                m_fire.present();   // a texture pixel per cell
            }
            // Stretched over the screen, smoothly; the raw bottom rows left out.
            neutrino::draw_texture(*m_smooth, screen, {.src = neutrino::rect{0, 0, fire_w, fire_h - 3}});
            neutrino::draw_text(neutrino::point{screen_w / 2, 120}, "PRESS FIRE", m_font,
                                {.color = neutrino::colors::white, .align = neutrino::text_align::center,
                                 .scale = 4.0f});
        }

    private:
        static constexpr int fire_w = 160;
        static constexpr int fire_h = 90;

        neutrino::indexed_canvas m_fire =
            neutrino::indexed_canvas::create(neutrino::dim{fire_w, fire_h}, fire_palette());   // all cold
        std::optional <neutrino::texture> m_smooth =
            neutrino::texture::create(neutrino::dim{fire_w, fire_h}, neutrino::texture_access::target);
        neutrino::random_generator m_dice{1};
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
};
```

The full source is `tutorials/howto/effects/fire.cc`; `neutrino_howto 57` opens it, and Escape goes back to the cards.

**Notes.**

- `texture::create` returns an empty optional when the driver refuses the texture; the scene then draws nothing rather than failing.
- The canvas's own members draw on it too, in palette entries: `m_fire.draw_rect_fill(neutrino::rect{60, 80, 40, 4}, 255)` throws a burst of full heat into the fire, which rises and dies away with the rest.
- After a device reset the canvas still has its pixels, and the next `present()` uploads them again. The target texture is drawn again every frame, so its restorer does nothing; without one, a device reset would lose it, which ends the application.
- The bottom rows — the raw random heat and the rows just above it, still blotchy — are cut off with the draw's `src`: the last three are left out.
- For a blocky, 1990s look, leave the texture out and present the canvas straight onto the screen, `m_fire.present(screen)`: each cell a 4 × 4 block, never mixed with its neighbours. The raw bottom rows then show; a canvas three rows taller, presented 12 units past the screen's bottom, hides them.
- A plasma or Voronoi cells are the same recipe with another rule. A palette-cycled backdrop is drawn once: `cycle_palette(first, last)` at each step turns the colours of its entries round, with no pixel rewritten ([Palettes](../concepts/drawing/canvas.md#palettes)).

---

## Fly through a starfield

![White streaks of different lengths and brightness on black, pointing out from the centre of the screen, longer and brighter toward the edges.](/img/howto/effects/starfield.png)

**The problem.** brix's backgrounds include a 3-D starfield: stars rushing toward the player out of the middle of the screen, dim far away and bright close by.

**The idea.** Give each star a place in 3-D: x and y from −1 to 1, and a depth z from 1, far, to almost 0, near. Each step it comes nearer, and one that passes the viewer starts again far away. A *perspective division* puts it on screen: x / z and y / z, so stars spread from the centre as they near, and move faster. Each star is drawn as a streak from where it was a moment ago to where it is now, which reads as speed, and its brightness is its nearness.

**The code.**

```cpp
class starfield_scene final : public neutrino::base_scene {
    public:
        starfield_scene() {
            for (star& s : m_stars) {
                s = new_star(m_dice.between(0.05f, 1.0f));
            }
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards
            for (star& s : m_stars) {
                s.z -= speed * dt.count();
                if (s.z < near_z) {
                    s = new_star(1.0f);   // passed us: a new one, far away
                }
            }
        }

        void render() override {
            neutrino::draw_rect_fill(screen, neutrino::colors::black);
            for (const star& s : m_stars) {
                const neutrino::render_pos now = project(s.x, s.y, s.z);
                const neutrino::render_pos before = project(s.x, s.y, s.z + streak);
                // Brighter as it comes nearer.
                const auto b = static_cast <std::uint8_t>(255.0f * (1.0f - s.z));
                neutrino::draw_line(before, now, neutrino::color{b, b, b});
            }
        }

    private:
        struct star {
            float x;
            float y;
            float z;   // 1 far .. near_z close
        };

        static constexpr float speed = 0.35f;     // depth units a second
        static constexpr float near_z = 0.05f;
        static constexpr float streak = 0.02f;    // how much depth a streak shows

        star new_star(float z) {
            return {m_dice.between(-1.0f, 1.0f), m_dice.between(-1.0f, 1.0f), z};
        }

        // Perspective: x / z, so near stars spread from the centre and move faster.
        [[nodiscard]] static neutrino::render_pos project(float x, float y, float z) {
            return {screen_w / 2.0f + 160.0f * x / z, screen_h / 2.0f + 160.0f * y / z};
        }

        neutrino::random_generator m_dice{3};
        std::array <star, 400> m_stars{};
};
```

The full source is `tutorials/howto/effects/starfield.cc`; `neutrino_howto 58` opens it, and Escape goes back to the cards.

**Notes.**

- Stars that leave the screen sideways are still moved until they pass the viewer; with 400 stars that costs nothing worth saving. Draws outside the screen are cut by the renderer.
- A longer `streak` gives the "jump to light speed" look; 0 gives dots (draw them with `draw_point` or a small `draw_rect_fill`).
- Flat scenery that scrolls at different speeds — hills behind a level, clouds behind the hills — is a different tool: parallax planes, each drawn through `camera::with_parallax` ([The camera](../concepts/drawing/camera.md)).
- As a game's backdrop, draw it into a layer of its own declared first: the game's layers lie over it.

---

## See also

- [Layers](../concepts/drawing/layers.md): the style's fields, on-demand layers, blend modes of layers.
- [Colour and blending](../concepts/drawing/colour-and-blending.md): what `add`, `mul` and `mod` compute, tint and opacity.
- [Shapes and lines](../concepts/drawing/shapes-and-lines.md): `line_params`, gradients, curves, `draw_geometry`.
- [The canvas and palettes](../concepts/drawing/canvas.md): pixels drawn on the CPU, palette entries and palette cycling, `present()`.
- [Pictures and textures](../concepts/drawing/pictures-and-textures.md): target and streaming textures, `lock()` and `update()`.
- [Screens and transitions](./screens-and-transitions.md): pause screens, fades, transitions and split screens.
- Drawing tutorial: [part 7, blend modes and trails](../tutorial/drawing/07-blend-modes.md), [part 8, shake and transitions](../tutorial/drawing/08-shake-and-transitions.md), [part 12, the night lake](../tutorial/drawing/12-night-lake.md).
