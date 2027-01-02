---
title: Screens and transitions
description: Recipes for a pause screen over the frozen game, a busy spinner that lets the game run on, fades from white and to black inside one scene, an iris transition of your own, a level title sliding in letter by letter, pixel art at a low resolution under crisp text, split screen, and a save-slot thumbnail.
---

# Screens and transitions

These recipes are about the whole screen: what lies over the game, how one screen turns into the next, and at what resolution each part is drawn. Some are scenes stacked on the game, told apart by their [flags](../concepts/scenes.md); some are layers of one scene, styled through `style_of(id)`; one is a transition of your own between two scenes. Read [Layers](../concepts/drawing/layers.md) and [Scenes, pictures and transitions](../concepts/drawing/scene-pictures-and-transitions.md) first. Each recipe is a whole program, a card of the How-to launcher, `neutrino_howto`. Where a recipe reacts to a key — P to pause, S to save, D for a lost life, I for the iris — so does its program, and the test that took its screenshot pressed that key, except for the fades, whose picture is the opening fade from white.

| Recipe | What you get | Tools |
|---|---|---|
| [Show a pause screen over the frozen game](#show-a-pause-screen-over-the-frozen-game) | the game standing still under a dimming veil | `scene_flags::pauses_below`, a layer's `opacity` |
| [Show a busy spinner while the game runs on](#show-a-busy-spinner-while-the-game-runs-on) | a spinner over a game that keeps moving | `scene_flags::none`, `std::future`, `line_params` |
| [Fade the level in from white and out to black](#fade-the-level-in-from-white-and-out-to-black) | fades inside one scene, the game running under them | a cover layer's `tint` and `opacity` |
| [Write a transition of your own: an iris](#write-a-transition-of-your-own-an-iris) | the old screen closing to a point, the new one opening from it; the old screen shrinking away in a circle | `update`, `draw`, `finished`, `draw_old`, `old_picture`, `draw_geometry` |
| [Slide a level title in letter by letter](#slide-a-level-title-in-letter-by-letter) | "LEVEL 12" arriving one letter at a time | `offset_of`, `draw_text`, easing |
| [Draw pixel art at a low resolution under crisp text](#draw-pixel-art-at-a-low-resolution-under-crisp-text) | a 320 × 180 world under a 640 × 360 HUD | `layer_settings::size` |
| [Split the screen between two players](#split-the-screen-between-two-players) | two views of one world, each following its player | two layers with a `destination`, two cameras |
| [Take a thumbnail for a save slot](#take-a-thumbnail-for-a-save-slot) | a small picture of the game in the save menu | `screenshot()`, `compose()`, `to_image()` |

Every scene here runs on a 640 × 360 screen. What the recipes share is in `tutorials/howto/screens_and_transitions/stage.hh`: `screen` is `neutrino::rect{0, 0, 640, 360}`, `screen_w` and `screen_h` its size, `draw_stage(x, y)` draws a sky, the ground, four crates and a ball at `(x, y)`, and `draw_game(seconds, font)` draws the game that the pause, the busy spinner and the save menu lie over: the stage with the ball bouncing across it, and the whole seconds at the top left.

---

## Show a pause screen over the frozen game

![The game dimmed to a third of its brightness, with PAUSED in large white letters and "P TO GO ON" under it; the ball hangs in mid-air.](/img/howto/screens-and-transitions/pause.png)

**The problem.** P should stop the game where it is, leave it visible but dimmed, and show that the game is paused. P again goes on.

**The idea.** A pause screen is a scene of its own, pushed over the game. Its `flags()` say what it does to the scenes below: `pauses_below` stops their `fixed_update()` but keeps drawing them. A game that draws only from the state its `fixed_update()` keeps freezes whole.

- **The dim is the pause scene's own drawing**: a translucent black rectangle. A scene's layers are combined onto its own picture, never onto the scenes below, so a `mul` layer cannot darken the game; the overlay's picture, translucent, is blended over it.
- **The veil fades in** through its layer's opacity, in the pause scene's own `fixed_update()`, which runs: only the scenes *below* it are paused.
- **Only the top scene gets the input**, so P reaches the pause scene and not the game.

**The code.** The game pushes the pause from its `fixed_update()`:

```cpp
if (in.pressed(neutrino::key::p)) {
    neutrino::push_scene(std::make_unique <pause_scene>());
}
```

```cpp
class pause_scene final : public neutrino::base_scene {
    public:
        // The game below shows, but stops.
        [[nodiscard]] neutrino::scene_flags flags() const override {
            return neutrino::scene_flags::pauses_below;
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // This scene's own update runs: the veil fades in over 0.2 s.
            float& opacity = style_of(m_veil).opacity;
            opacity = std::min(1.0f, opacity + dt.count() / 0.2f);
            if (in.pressed(neutrino::key::p) || in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
            }
        }

        void render() override {
            if (neutrino::needs_redraw(m_veil)) {
                WITH_LAYER(m_veil) {
                    neutrino::draw_rect_fill(screen, neutrino::color{0, 0, 0, 160});   // dims the game
                    neutrino::draw_text(neutrino::point{screen_w / 2, 130}, "PAUSED", m_font,
                                        {.align = neutrino::text_align::center, .scale = 3.0f});
                    neutrino::draw_text(neutrino::point{screen_w / 2, 200}, "P TO GO ON", m_font,
                                        {.color = neutrino::colors::light_gray,
                                         .align = neutrino::text_align::center});
                }
            }
        }

    private:
        neutrino::layer_id m_veil = declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                                   .style = {.opacity = 0.0f}});
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
};
```

The full source is `tutorials/howto/screens_and_transitions/pause.cc`; `neutrino_howto 61` opens it, and Escape goes back to the cards.

**Notes.**

- `push_scene()` and `pop_scene()` are queued: the stack changes at the next event pump, not on the line that calls them.
- The game gets `on_pause()` when the pause is pushed and `on_resume()` when it is popped: the place to stop and start its music.
- The veil never changes, so it is an on-demand layer, drawn once. Its fade is only its opacity.
- To show the frozen game a second time, small, on a card in the menu, give the pause scene a compositor that draws `c.below().back()`, the game's finished picture, with `draw_texture`: [Drawing tutorial, part 11](../tutorial/drawing/11-pause-overlay.md) does it.
- With `hides_below` added to the flags, the game is not drawn at all: a full-screen menu rather than an overlay.
- Escape closes the pause too: in the program, a first Escape goes back to the game and a second to the cards.

---

## Show a busy spinner while the game runs on

![The game, lightly dimmed, with a ring of twelve short white spokes in the middle of the screen, one bright and the rest fading round behind it, and the word SAVING under it; the ball is in flight.](/img/howto/screens-and-transitions/busy.png)

**The problem.** While the game saves or loads in the background, it shows a spinner, as Warlords' busy overlay does. The game below should not stop — its animations, its music, the work the spinner waits for — but the player's clicks should not reach it.

**The idea.** An overlay scene with `scene_flags::none`: the game below is still updated and drawn. Input works separately from pausing: live input goes to the top scene only, unless it passes it on with `passes_input`, so the game below runs with an empty input snapshot — nothing pressed, the pointer off the screen. The overlay takes a `std::future` of the work, checks it every step without waiting, and pops itself when it is ready.

- **The spinner** is twelve spokes round a circle. The head moves on one spoke at a time, and each spoke behind it is fainter: a fading tail that turns with the head.
- **Pop once.** Several fixed steps can run before the queued pop is done; a flag keeps the overlay from popping the game too.
- **`get()`** on the finished future throws the work's exception, if it threw, and a scene that throws ends the application: a failed save is not silently ignored. A failure the game expects — a full disk — is the work's to catch and report.

**The code.** The game pushes the overlay with the work when S is pressed; here the work is a stand-in that sleeps (`3s` is a literal of `std::chrono_literals`):

```cpp
if (in.pressed(neutrino::key::s)) {
    neutrino::push_scene(std::make_unique <busy_scene>(
        std::async(std::launch::async, [] { std::this_thread::sleep_for(3s); }), "SAVING"));
}
```

```cpp
// A spinner of 12 spokes: the head moves on a spoke at a time, the others fade behind it.
void draw_spinner(neutrino::render_pos centre, float seconds) {
    constexpr int spokes = 12;
    constexpr float turn = 1.0f;   // seconds per turn
    const int head = static_cast <int>(seconds / turn * spokes) % spokes;
    neutrino::line_params spoke{.width = 5.0f, .ends = neutrino::line_end::round};
    for (int i = 0; i < spokes; ++i) {
        const int behind = (head - i + spokes) % spokes;                       // 0 is the head
        const float angle = 6.2831853f * static_cast <float>(i) / spokes;     // clockwise from the top
        const neutrino::render_delta out{std::sin(angle), -std::cos(angle)};  // one unit along the spoke
        const auto alpha = static_cast <std::uint8_t>(255 - behind * 200 / (spokes - 1));
        spoke.width_gradient = {neutrino::color{240, 240, 240, alpha}};
        neutrino::draw_line(centre + 12.0f * out, centre + 26.0f * out, spoke);
    }
}

class busy_scene final : public neutrino::base_scene {
    public:
        busy_scene(std::future <void> work, std::string caption)
            : m_work(std::move(work)), m_caption(std::move(caption)) {
        }

        // An overlay: the game below keeps running and drawing.
        [[nodiscard]] neutrino::scene_flags flags() const override {
            return neutrino::scene_flags::none;
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot&) override {
            m_time += dt.count();
            if (!m_done && m_work.wait_for(std::chrono::seconds{0}) == std::future_status::ready) {
                m_work.get();            // the work's exception, if it threw, ends the game here
                m_done = true;           // pop once: more steps may run before the pop is done
                neutrino::pop_scene();
            }
        }

        void render() override {
            neutrino::draw_rect_fill(screen, neutrino::color{0, 0, 0, 120});
            draw_spinner(neutrino::render_pos{screen_w / 2.0f, screen_h / 2.0f}, m_time);
            neutrino::draw_text(neutrino::point{screen_w / 2, screen_h / 2 + 40}, m_caption, m_font,
                                {.align = neutrino::text_align::center});
        }

    private:
        std::future <void> m_work;
        std::string m_caption;
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        float m_time = 0.0f;
        bool m_done = false;
};
```

The full source is `tutorials/howto/screens_and_transitions/busy.cc`; `neutrino_howto 62` opens it, and Escape goes back to the cards.

**Notes.**

- The scene has no layers, so it draws straight onto its picture, which is blended over the game's.
- Work on another thread must not draw, make textures or fonts, or touch scenes: those belong to the main thread. Load and decode files there; make the textures when the overlay pops.
- The game is not told anything when the overlay comes or goes: it gets no `on_pause()` or `on_resume()`, because it never stopped.
- To let the game keep its input too — a spinner in a corner that does not block play — add `scene_flags::passes_input`.
- The overlay gets the input and does nothing with it: while it shows, Escape does nothing either, and the save runs to its end.

---

## Fade the level in from white and out to black

![The stage washed out by a white haze that is clearing; the crates and the ball show faintly through it, and LIVES 3 at the top left is pale too.](/img/howto/screens-and-transitions/fades.png)

**The problem.** In Krypton Egg a level fades in from white when it starts, and the screen fades to black when the player dies, before the level starts again. The game goes on under both fades: the paddle's death animation plays while the screen darkens.

**The idea.** A *cover* layer, declared last so it lies over the world and the HUD, holds one white rectangle, drawn once. Its style does the rest:

- **`tint` picks the colour.** A tint multiplies, and white times any colour is that colour: tint white for the level start, black for a death.
- **`opacity` is the fade.** From 1 to 0 the level appears; from 0 to 1 it goes. Nothing else is redrawn.

A tint on the world's own layer could fade it to black, but never to white: a tint can only darken. Hence a cover.

**The code.** D stands for the player losing a life; the ball rolls on under both fades.

```cpp
class level_scene final : public neutrino::base_scene {
    public:
        void on_enter() override {
            start_fade(neutrino::colors::white, 1.0f, 0.0f, 0.6f);   // the level appears
        }

        // Called when the player loses a life: here, on D.
        void die() {
            start_fade(neutrino::colors::black, 0.0f, 1.0f, 0.8f);
            m_dying = true;
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            if (in.pressed(neutrino::key::d) && !m_dying) {
                die();
            }
            const float seconds = dt.count();
            m_time += seconds;
            m_fade_t = std::min(1.0f, m_fade_t + seconds / m_fade_time);
            style_of(m_cover).opacity = std::lerp(m_fade_from, m_fade_to, m_fade_t);
            if (m_dying && m_fade_t >= 1.0f) {        // black: start the level again
                m_dying = false;
                m_time = 0.0f;                        // here, the whole level
                start_fade(neutrino::colors::white, 1.0f, 0.0f, 0.6f);
            }
        }

        void render() override {
            WITH_LAYER(m_world) {
                draw_stage(40.0f + std::fmod(160.0f * m_time, 560.0f), 240.0f);
            }
            WITH_LAYER(m_hud) {
                neutrino::draw_text(neutrino::point{16, 16}, "LIVES 3", m_font);
            }
            if (neutrino::needs_redraw(m_cover)) {
                WITH_LAYER(m_cover) {
                    neutrino::draw_rect_fill(screen, neutrino::colors::white);   // tinted when shown
                }
            }
        }

    private:
        // The cover goes from `from` to `to` opacity in `seconds`, in colour `c`.
        void start_fade(neutrino::color c, float from, float to, float seconds) {
            style_of(m_cover).tint = c;
            m_fade_from = from;
            m_fade_to = to;
            m_fade_time = seconds;
            m_fade_t = 0.0f;
        }

        neutrino::layer_id m_world = declare_layer();
        neutrino::layer_id m_hud = declare_layer();
        neutrino::layer_id m_cover = declare_layer({.redraw = neutrino::redraw_mode::on_demand});
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        float m_time = 0.0f;
        float m_fade_from = 0.0f;
        float m_fade_to = 0.0f;
        float m_fade_time = 1.0f;
        float m_fade_t = 1.0f;
        bool m_dying = false;
};
```

**A fade in the scene, or a transition between scenes?** When the screen changes into *another scene* — the menu into the game, the game into the game-over screen — use a transition instead:

{/* not an excerpt */}
```cpp
neutrino::replace_scene(std::make_unique <level_scene>(),
                        neutrino::fade_through{.duration = neutrino::sim_duration{1.2f},
                                               .color = neutrino::colors::black});
```

| | A cover layer | `fade_through` |
|---|---|---|
| Between | moments of one scene | two scenes |
| The game during the fade | runs: animations play, timers count | the new scene is held: drawn, but no `fixed_update()` and no input until the end |
| Colours | any, and a different one in and out | one opaque colour, through the middle |
| Timing | any: 0.6 s in, 0.8 s out, held as long as you like | one duration, half out and half in |
| What fades | the layers below the cover; a HUD declared after it stays | the whole picture |

The full source is `tutorials/howto/screens_and_transitions/fades.cc`; `neutrino_howto 63` opens it, and Escape goes back to the cards.

**Notes.**

- Declare the cover before the HUD instead, and the score stays readable through every fade.
- `std::lerp` (`<cmath>`) gives a linear fade. For a gentler start and end, run `m_fade_t` through a smoothstep, `t * t * (3 - 2 * t)`, first.
- The cover at opacity 0 still costs one quad a frame.

---

## Write a transition of your own: an iris

![A black screen with a circle cut out of it at the right of the middle, through which the old blue title screen shows: part of LEVEL 1 and a yellow ball.](/img/howto/screens-and-transitions/iris.png)

**The problem.** A cartoon ending: the screen closes in a shrinking circle on the hero, goes black, and the next level opens out of a circle at the same place.

**The idea.** A transition is any movable type with `update(sim_duration)`, `draw(const transition_frame&) const` and `finished() const`. Give it to `replace_scene` (or `push_scene`, `pop_scene`). The new scene comes in at once, but held: it is drawn every frame, with no `fixed_update()` and no input, and the transition's `draw()` is called over it until `finished()` is true.

`draw()` may use the whole painter. `transition_frame::draw_old(part, dst, tint)` draws a rectangle of the old picture — all of it, a part, moved, stretched or tinted — and a ring of black triangles covers everything outside a circle:

- **First half:** the old picture, whole, with `draw_old(area, area)`; the black ring over it, its hole shrinking to nothing.
- **Second half:** no old picture, so the new scene shows; the black ring over it, its hole growing until it is off the screen.

**The code.** The program shows two title cards, LEVEL 1 and LEVEL 2, each with the hero, a yellow ball; I changes one into the other through the iris.

```cpp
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
```

Given to a scene change as it is, centred on the hero's place on the screen. The card's `fixed_update()` does it, and `other_level()` makes the other level's card: level 1's leads to level 2's, and level 2's back to level 1's:

```cpp
// The hero's place on the screen: each iris closes on it and opens from it.
constexpr neutrino::render_pos hero{420.0f, 220.0f};
// ...
// I: the iris, closing on the hero and opening on the other level's card.
if (in.pressed(neutrino::key::i)) {
    neutrino::replace_scene(other_level(), iris{hero});
}
```

The full source is `tutorials/howto/screens_and_transitions/iris.cc`; `neutrino_howto 64` opens it, and Escape goes back to the cards.

**Notes.**

- `draw()` is `const`: keep the transition's state in its members, change it in `update()`, which runs once per fixed step, and only draw in `draw()`.
- The radius goes with the square of the time left, so the circle closes fast and slows down on the hero.
- A transition that throws ends the application, as a scene does; check arguments in its constructor.

### The old picture in a circle

![The old blue title screen, LEVEL 1 and its yellow ball, inside a large circle; outside it, the green stripes of the new level.](/img/howto/screens-and-transitions/iris_out.png)

The iris above covers. To show the old picture *inside* a shape and the new scene *outside* it — the old level shrinking away into a circle — draw the old picture through the shape. `f.old_picture()` is the old picture as a texture, spread over `f.area()`, so `draw_geometry` shows it through any triangles: a fan of a circle, each corner's uv its place in the area, from 0 to 1:

```cpp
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
```

The transition is `iris_out`: the iris's constructor, members, `update()` and `finished()`, with a `draw()` of one call, the radius shrinking from the area's diagonal to nothing:

```cpp
void draw(const neutrino::transition_frame& f) const {
    const neutrino::render_rect area = f.area();
    const float left = 1.0f - std::min(1.0f, m_time / m_duration);   // 1..0
    draw_old_in_circle(f, m_centre, std::hypot(area.w, area.h) * left * left);
}
```

In the program, O changes the card through it, centred on the hero as the iris is:

```cpp
// O: this card shrinking away into a circle round the hero.
if (in.pressed(neutrino::key::o)) {
    neutrino::replace_scene(other_level(), iris_out{hero});
}
```

The same fan draws the old picture in any shape: a star, a heart, a closing door. Its edge is as smooth as the shape has sides.

---

## Slide a level title in letter by letter

![The stage with the gold letters L, E, V, E and L in flight from the right toward their places in the middle of the screen, the later letters further behind.](/img/howto/screens-and-transitions/level_intro.png)

**The problem.** Krypton Egg starts a level by sliding "LEVEL 12" in, one letter after another, each from the right edge to its place. brix slides the board's tiles in from the sides the same way.

**The idea.** Draw the title one letter at a time, each with its own clock: letter *i* starts `i × delay` after the first, slides for a fixed time, and stops at its place. `offset_of(text, font, i, params)` gives where letter *i* starts in the laid-out title, so the letters land exactly where `draw_text` would put the whole word, spaces and all. An ease-out curve makes each letter arrive fast and settle gently. The title is on a layer of its own, which fades out through its opacity when the level begins.

**The code.** R sets the clock back, and the title slides in again.

```cpp
class intro_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            if (in.pressed(neutrino::key::r)) {
                m_intro = 0.0f;                      // the title slides in again
            }
            m_intro += dt.count();
            // Hold the title, then fade it out.
            style_of(m_title).opacity = std::clamp((fade_at + 0.4f - m_intro) / 0.4f, 0.0f, 1.0f);
        }

        void render() override {
            WITH_LAYER(m_world) {
                draw_stage(320.0f, 260.0f);
            }
            if (m_intro < fade_at + 0.4f) {
                WITH_LAYER(m_title) {
                    draw_title("LEVEL 12");
                }
            }
        }

    private:
        static constexpr float delay = 0.08f;    // between two letters
        static constexpr float slide = 0.5f;     // one letter's slide
        static constexpr float fade_at = 2.0f;   // when the title starts to go

        void draw_title(std::string_view title) {
            const neutrino::text_params look{.color = neutrino::colors::gold, .scale = 4.0f};
            const int left = (screen_w - neutrino::measure(title, m_font, look).width) / 2;
            for (std::size_t i = 0; i < title.size(); ++i) {
                // Where the letter ends: after the letters before it.
                const int end_x = left + neutrino::offset_of(title, m_font, i, look).x;
                const float t = std::clamp((m_intro - delay * static_cast <float>(i)) / slide, 0.0f, 1.0f);
                const float eased = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);   // fast, then gentle
                const float x = std::lerp(static_cast <float>(screen_w), static_cast <float>(end_x), eased);
                neutrino::draw_text(neutrino::point{static_cast <int>(std::lround(x)), 120}, title.substr(i, 1),
                                    m_font, look);
            }
        }

        neutrino::layer_id m_world = declare_layer();
        neutrino::layer_id m_title = declare_layer();
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        float m_intro = 0.0f;
};
```

The full source is `tutorials/howto/screens_and_transitions/level_intro.cc`; `neutrino_howto 65` opens it, and Escape goes back to the cards.

**Notes.**

- `title.substr(i, 1)` is one byte: right for ASCII titles. For UTF-8 text, step through whole characters instead.
- Once the title has faded, `render()` stops pushing its layer, and an every-frame layer that is not pushed shows nothing and costs nothing.
- Other entrances are the same loop with another rule: letters dropping from above (animate y), growing from nothing (draw each with a `scale` from 0 up), or brix's tiles sliding in from the four sides in turn.
- Positions are whole render units, as text is placed on whole pixels.

---

## Draw pixel art at a low resolution under crisp text

![A pixel-art strip of grass and earth with coins and a small blue ghost, each art pixel a 2 by 2 block, under a HUD box whose white and gold text is drawn with pixels half that size.](/img/howto/screens-and-transitions/low_res.png)

**The problem.** Krypton Egg's art is 320 × 200 pixels, and the port runs the whole game at that size. But a modern HUD, a console or a menu wants text at twice the resolution or more, while the playfield keeps its big pixels.

**The idea.** Give the world's layer a **size of its own**: `layer_settings::size = {320, 180}`. Everything drawn into it is in its own pixels, from (0, 0) to (319, 179), and the layer is stretched over the 640 × 360 screen when it is combined, nearest-filtered, so each art pixel becomes a crisp 2 × 2 block and moves in whole steps of it. The HUD's layer has no size of its own: it follows the screen, and its text is drawn at full resolution.

**The code.** `tile_pictures()` cuts the sheet into 16 × 16 pictures; the tile constants (`grass_tile`, `coin_tile`, `ghost_tile`, …) are cells of it. The sheet is the tutorials' `tutorials/assets/arcade_platformer.png` in the repository, shipped in an `assets` folder beside the program and found through `program_folder()` wherever the program was started from ([The program's folder](../concepts/game-files.md#the-programs-folder)). The split screen below draws the same tiles, so they are in a header of their own, `tiles.hh`:

```cpp
[[nodiscard]] inline neutrino::image_atlas tile_pictures() {
    return neutrino::build_atlas(neutrino::slice_grid(
        neutrino::load_image(neutrino::program_folder() / "assets" / "arcade_platformer.png"), {.cell = {16, 16}}));
}

// tile_pictures() makes the atlas again if the GPU loses it.
[[nodiscard]] inline neutrino::atlas load_tiles() {
    return neutrino::atlas::create(tile_pictures(), neutrino::atlas_texture_format::rgba,
                                   neutrino::texture_filter::nearest, tile_pictures);
}
```

```cpp
class low_res_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            m_time += dt.count();
        }

        void render() override {
            WITH_LAYER(m_world) {
                // In the world's own pixels: 320 x 180.
                neutrino::draw_rect_fill(neutrino::rect{0, 0, world_w, world_h}, neutrino::color{90, 160, 230});
                for (int x = 0; x < world_w; x += 16) {
                    neutrino::draw_picture(neutrino::point{x, 128}, m_tiles.address(grass_tile));
                    neutrino::draw_picture(neutrino::point{x, 144}, m_tiles.address(dirt_tile));
                    neutrino::draw_picture(neutrino::point{x, 160}, m_tiles.address(dirt_tile));
                }
                for (int x = 40; x < world_w; x += 60) {
                    neutrino::draw_picture(neutrino::point{x, 96}, m_tiles.address(coin_tile));
                }
                const float ghost_x = 20.0f + std::fmod(30.0f * m_time, 280.0f);
                neutrino::draw_picture(neutrino::render_pos{ghost_x, 112.0f}, m_tiles.address(ghost_tile));
            }
            WITH_LAYER(m_hud) {
                // In render units: 640 x 360, so a letter's pixel is half a world pixel.
                neutrino::draw_rect_fill(neutrino::rect{8, 8, 236, 40}, neutrino::color{0, 0, 0, 150});
                neutrino::draw_text(neutrino::point{16, 12}, "SCORE 001200", m_font);
                neutrino::draw_text(neutrino::point{16, 28}, "COINS x5   LIVES x3", m_font,
                                    {.color = neutrino::colors::gold});
            }
        }

    private:
        static constexpr int world_w = 320;
        static constexpr int world_h = 180;

        neutrino::layer_id m_world = declare_layer({.size = neutrino::dim{world_w, world_h}});
        neutrino::layer_id m_hud = declare_layer();
        neutrino::atlas m_tiles = load_tiles();
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        float m_time = 0.0f;
};
```

The full source is `tutorials/howto/screens_and_transitions/low_res.cc`; `neutrino_howto 66` opens it, and Escape goes back to the cards.

**Notes.**

- Atlases are filtered linearly by default; pass `texture_filter::nearest` for pixel art, so a picture drawn at another size or a fractional place stays sharp.
- A small layer is cheap: 320 × 180 pixels. A layer without a size of its own has the pixels of the window it is drawn into: 1280 × 720 in a window twice the render size, sixteen times as many.
- The pointer is in render units. A click on the world is at half its coordinates in the world's pixels here: `in.pointer().render.x / 2`.
- The world layer is stretched over the render area whatever the window's size; choose a logical size that is a whole multiple of it (640 × 360 for 320 × 180) so every art pixel is the same size.
- Rotating or scaling the world's layer through its style turns its big pixels as blocks: a rotated low-resolution layer looks like rotated pixel art, not like art drawn rotated.

---

## Split the screen between two players

![The screen split down the middle by a black bar: on the left a blue ghost on an earth floor near a strip of water at the map's edge, on the right an orange creature elsewhere on the same floor, each view showing gem blocks round its player.](/img/howto/screens-and-transitions/split_screen.png)

**The problem.** Two players share one screen, each with a view of the same world that follows them.

**The idea.** One layer per view, each with a size of its own — half the screen, 320 × 360 — and a `destination` that puts it on its half. The world is drawn twice, once into each layer, through each player's camera. A camera centres its target in the layer being drawn, so each view is centred on its player without any offset maths, and `visible_world_bounds` gives what each view shows, to cull.

Why not one layer drawn twice by a compositor? A compositor can show two parts of one picture, but both are the same drawing through the same camera. Two players far apart need two drawings.

**The code.** `tile_at(tx, ty)` picks a tile of the map, `map_w` × `map_h`, 64 × 48 tiles: water round the edge, earth inside, a gem block here and there. `walk()` moves a player by the keys held — W A S D for player 1, the arrows for player 2 — and keeps it on the earth.

```cpp
class split_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            if (in.pressed(neutrino::mouse_button::left)) {
                drop_coin(in.pointer().render);
            }
            const float seconds = dt.count();
            walk(m_one, in, seconds, neutrino::key::w, neutrino::key::a, neutrino::key::s, neutrino::key::d);
            walk(m_two, in, seconds, neutrino::key::up, neutrino::key::left, neutrino::key::down,
                 neutrino::key::right);
            m_left.target = m_one;     // each view follows its player
            m_right.target = m_two;
        }

        void render() override {
            WITH_LAYER(m_left_view) {
                draw_world(m_left);
            }
            WITH_LAYER(m_right_view) {
                draw_world(m_right);
            }
            WITH_LAYER(m_hud) {
                neutrino::draw_rect_fill(neutrino::rect{screen_w / 2 - 2, 0, 4, screen_h},
                                         neutrino::colors::black);
                neutrino::draw_text(neutrino::point{12, 10}, "PLAYER 1", m_font);
                neutrino::draw_text(neutrino::point{screen_w / 2 + 12, 10}, "PLAYER 2", m_font);
            }
        }

    private:
        static constexpr neutrino::dim view_size{screen_w / 2, screen_h};

        // The whole world as one camera sees it, culled to what it shows.
        void draw_world(const neutrino::camera& cam) {
            WITH_STATE() {
                neutrino::set_camera(cam);
                const neutrino::world_bounds shown = neutrino::visible_world_bounds(cam);
                const auto tile_of = [](float w) { return static_cast <int>(std::floor(w / 16.0f)); };
                const int x0 = std::max(0, tile_of(shown.min.x));
                const int y0 = std::max(0, tile_of(shown.min.y));
                const int x1 = std::min(map_w - 1, tile_of(shown.max.x));
                const int y1 = std::min(map_h - 1, tile_of(shown.max.y));
                neutrino::draw_rect_fill(neutrino::rect{0, 0, view_size.width, view_size.height},
                                         neutrino::color{40, 40, 60});
                for (int ty = y0; ty <= y1; ++ty) {
                    for (int tx = x0; tx <= x1; ++tx) {
                        const neutrino::world_pos at{16.0f * static_cast <float>(tx),
                                                     16.0f * static_cast <float>(ty)};
                        neutrino::draw_picture(at, m_tiles.address(tile_at(tx, ty)));
                    }
                }
                const neutrino::quad_params centred{.pivot = neutrino::anchor::centre};
                if (m_coin) {
                    neutrino::draw_picture(*m_coin, m_tiles.address(coin_tile), centred);
                }
                neutrino::draw_picture(m_one, m_tiles.address(ghost_tile), centred);
                neutrino::draw_picture(m_two, m_tiles.address(creature_tile), centred);
            }
        }

        // ... drop_coin(), in the notes

        // Each view a layer of its own size, put on its half of the screen.
        neutrino::layer_id m_left_view = declare_layer(
            {.size = view_size,
             .style = {.destination = neutrino::to_render_rect(neutrino::rect{0, 0, screen_w / 2, screen_h})}});
        neutrino::layer_id m_right_view = declare_layer(
            {.size = view_size,
             .style = {.destination = neutrino::to_render_rect(
                           neutrino::rect{screen_w / 2, 0, screen_w / 2, screen_h})}});
        neutrino::layer_id m_hud = declare_layer();
        neutrino::atlas m_tiles = load_tiles();
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        neutrino::camera m_left{.zoom = 2.0f};
        neutrino::camera m_right{.zoom = 2.0f};
        neutrino::world_pos m_one{80.0f, 200.0f};
        neutrino::world_pos m_two{560.0f, 420.0f};
        std::optional <neutrino::world_pos> m_coin;    // where the last click dropped a coin
};
```

The full source is `tutorials/howto/screens_and_transitions/split_screen.cc`; `neutrino_howto 67` opens it, and Escape goes back to the cards.

**Notes.**

- The camera is painter state: `WITH_STATE()` round `draw_world` puts the scene's own camera back after each view.
- The views' pixels are render units here (320 × 360 layers on 320 × 360 halves). Give them half the size for chunkier pixel art, as in the previous recipe.
- **Picture-in-picture** is a third view: a small layer, `declare_layer({.size = neutrino::dim{160, 90}, .style = {.destination = neutrino::render_rect{464, 16, 160, 90}}})`, drawn through a camera with a small zoom, `neutrino::camera m_overview{.zoom = 0.25f}`, for an overview of the map. A small copy of the same view, with no second drawing, is a compositor drawing the layer's texture small ([The compositor](../concepts/drawing/compositor.md)).
- Each view costs a full drawing of what it shows: culling with `visible_world_bounds` keeps that to the tiles in view.
- **A click in a view.** The mouse is in render units of the whole screen, and `to_world_coords` outside `render()` centres on the middle of the whole screen, not of a view. Ask the scene instead: `world_under(layer, p, camera)` undoes the layer's destination, then applies the camera as a draw into that layer does, and gives nothing where `p` is off the view. A click drops a coin on the world point under it, and both views show the coin:

  ```cpp
  // A click at p: the world point under it, in whichever view it is on.
  void drop_coin(neutrino::render_pos p) {
      if (const std::optional <neutrino::world_pos> under = world_under(m_left_view, p, m_left)) {
          m_coin = *under;
      }
      if (const std::optional <neutrino::world_pos> under = world_under(m_right_view, p, m_right)) {
          m_coin = *under;
      }
  }
  ```

---

## Take a thumbnail for a save slot

![A SAVE GAME menu over the dimmed game, with three slots: the first shows a small picture of the game with its sky, crates and ball, framed in gold; the other two read EMPTY.](/img/howto/screens-and-transitions/thumbnail.png)

**The problem.** A save menu shows, in each slot, a small picture of the game at the moment it was saved.

**The idea.** `screenshot()` returns what the window shows, as an image: every visible scene drawn again at the window's size. Take it in `fixed_update()` when the player asks to save, *before* the save menu is pushed, so the picture holds the game and not the menu. Then make it small and keep it:

1. **A texture of the screenshot**, with `texture::from_image`, linear-filtered so it shrinks smoothly.
2. **Drawn small into a target texture** with `compose()`: 160 × 90 pixels instead of the whole window's.
3. **Read back with `to_image()`**, and kept as a fixed texture whose producer holds that picture and gives a copy of it if the GPU loses the texture. A target texture loses its pixels when the GPU resets its render targets, and a fixed texture without a producer is lost at a device reset, which ends the application.

**The code.** The game opens the save menu with the thumbnail when F5 is pressed:

```cpp
if (in.pressed(neutrino::key::f5)) {
    // The picture first: the menu is not on the screen yet.
    std::optional <neutrino::texture> thumbnail = make_thumbnail(neutrino::dim{160, 90});
    neutrino::push_scene(std::make_unique <save_menu_scene>(std::move(thumbnail)));
}
```

```cpp
// A small copy of what the window shows now. Call it where a scene is not being drawn:
// fixed_update(), an event handler.
[[nodiscard]] std::optional <neutrino::texture> make_thumbnail(neutrino::dim size) {
    std::optional <neutrino::texture> shot = neutrino::texture::from_image(neutrino::screenshot());
    std::optional <neutrino::texture> small = neutrino::texture::create(size, neutrino::texture_access::target);
    if (!shot || !small) {
        return std::nullopt;
    }
    shot->set_filter(neutrino::texture_filter::linear);   // smoother when shrunk
    small->compose([&] {
        neutrino::draw_texture(*shot, neutrino::rect{0, 0, size.width, size.height});
    });
    // Kept as a fixed texture: a target texture loses what it holds at a device reset. Its
    // producer keeps the picture, and gives a copy of it after one.
    auto picture = std::make_shared <const neutrino::image>(small->to_image());
    return neutrino::texture::from_image(*picture, [picture] { return neutrino::copy_image(*picture); });
}

class save_menu_scene final : public neutrino::base_scene {
    public:
        explicit save_menu_scene(std::optional <neutrino::texture> thumbnail)
            : m_thumbnail(std::move(thumbnail)) {
        }

        [[nodiscard]] neutrino::scene_flags flags() const override {
            return neutrino::scene_flags::pauses_below;
        }

        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
            }
        }

        void render() override {
            neutrino::draw_rect_fill(screen, neutrino::color{0, 0, 0, 150});
            neutrino::draw_text(neutrino::point{screen_w / 2, 40}, "SAVE GAME", m_font,
                                {.align = neutrino::text_align::center, .scale = 2.0f});
            for (int slot = 0; slot < 3; ++slot) {
                const neutrino::rect frame{60 + slot * 180, 120, 160, 90};
                neutrino::draw_rect_fill(frame, neutrino::color{30, 30, 40});
                if (slot == 0 && m_thumbnail) {
                    neutrino::draw_texture(*m_thumbnail, frame);
                } else {
                    neutrino::draw_text(neutrino::point{frame.x + 80, frame.y + 37}, "EMPTY", m_font,
                                        {.color = neutrino::colors::gray, .align = neutrino::text_align::center});
                }
                neutrino::draw_rect(neutrino::rect{frame.x - 2, frame.y - 2, frame.w + 4, frame.h + 4},
                                    slot == 0 ? neutrino::colors::gold : neutrino::colors::dim_gray);
                neutrino::draw_text(neutrino::point{frame.x, frame.y + 100}, "SLOT " + std::to_string(slot + 1),
                                    m_font);
            }
        }

    private:
        std::optional <neutrino::texture> m_thumbnail;
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
};
```

The full source is `tutorials/howto/screens_and_transitions/thumbnail.cc`; `neutrino_howto 68` opens it, and Escape goes back to the cards.

**Notes.**

- `screenshot()` fails inside `render()`, a compositor, or with a texture bound: frames do not nest. `fixed_update()` and event handlers are the places for it.
- It draws every scene once more, so it relies on `render()` not changing the game. It costs one extra frame, only when called.
- **Device resets.** Under the default `texture_loss_policy::producers`, a fixed texture is made again from its producer; here it copies the picture the producer holds. The screenshot's own texture needs none: it lives only inside `make_thumbnail()`, and a reset comes only between frames. An application run with `application_config::texture_loss = neutrino::texture_loss_policy::cpu_images` keeps a CPU copy of every atlas and fixed texture made without a producer instead, and restores it from that copy; a target texture still needs its restorer.
- Shrinking a 1280 × 720 picture to 160 × 90 in one step samples only some of its pixels; fine detail can shimmer. Shrinking in two steps through a 640 × 360 texture gives a smoother picture.
- The picture is what the window shows, letterbox bars included when the window's shape differs from the game's.
- The program keeps the picture only in memory, with the slot. A game also writes it with the save, in [the player's files](../concepts/player-files.md), where each user has a folder of their own, and a failed write is reported rather than thrown, so the save menu can say so.

---

## See also

- [Scenes](../concepts/scenes.md): the scene stack, flags, input from the top down, the lifecycle.
- [Scenes, pictures and transitions](../concepts/drawing/scene-pictures-and-transitions.md): how scenes reach the window, `screenshot()`, the built-in transitions, `transition_frame`.
- [Layers](../concepts/drawing/layers.md): sizes of their own, destinations, opacity and tint.
- [The camera](../concepts/drawing/camera.md): targets, zoom, culling, parallax.
- [Effects](./effects.md): shakes, flashes, darkness and trails.
- Drawing tutorial: [part 11, a pause overlay](../tutorial/drawing/11-pause-overlay.md), [part 16, layer effects and transitions](../tutorial/drawing/16-layer-effects-and-transitions.md).
