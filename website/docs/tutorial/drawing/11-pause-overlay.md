---
sidebar_position: 11
title: "Part 11: A Pause Overlay"
description: P pauses the night lake — a second scene pushed over it stops it, dims it with a translucent veil, and shows the frozen lake again on a card, drawn from the picture of the scene below.
---

# Part 11: A Pause Overlay

Parts 6 to 10 drew everything in one scene. A pause menu is a second scene: pushed over the game, it stops it, and popped, it goes back to it. In this part P pauses the lake. A veil dims it, the word PAUSED appears, and the frozen lake is shown again on a card that bobs gently, drawn from the lake's finished picture.

| Scene | What it does | Engine API |
|---|---|---|
| The lake | The scenery, the boat and the buoys, the key bar; P pushes the pause | `push_scene()`, the default `flags()` |
| The pause | Stops the lake, draws a translucent veil, and puts the lake's picture on a card; P or Escape pops it | `flags()` returning `pauses_below`, `pop_scene()`, `c.below()`, `draw_texture()` |

The full source is `tutorials/drawing/11_pause_overlay.cc`. The scene stack and its flags are described on the [Scenes](../../concepts/scenes.md) concept page, and how its scenes reach the window under [How scenes are drawn](../../concepts/scenes.md#how-scenes-are-drawn).

---

## The theory

### A stack of scenes

A game is made of screens: a title, the play, a pause menu, a dialog. The screens stack: a pause menu opens over the play and closes back to it. Engines keep a stack of scenes for this (a pushdown automaton of game states). Push a scene to open it on top; pop it to go back to the one below.

A scene on top says what happens to the scenes below it:

- **Are they still drawn?** An overlay lets them show.
- **Are they still updated?** A pause stops them.
- **Do they still get the input?** Usually only the top scene does.

Pausing is not hiding. The game below a pause menu is still drawn, so it shows, but its simulation stops, so it stands still.

### An overlay that uses the picture below

An overlay often wants more than to draw over the game: to blur it, darken it, or show it small. For that it needs the finished picture of the scenes below, as a texture it can draw. In neutrino a compositor gets exactly that.

---

## The mechanics

### Step 1: The lake pushes the pause

The lake is the scene the launcher's card opens. It has three layers, as in [part 6](./06-layers.md): the scenery, drawn once; the boat and the buoys, in a 320×180 layer of their own, drawn every frame; and the key bar.

```cpp
lake_scene()
    : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
      m_world(declare_layer({.size = neutrino::dim{world_w, world_h}})),
      m_keys(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
}
```

Its `flags()` keeps the default, `hides_below | pauses_below`: a full-screen scene. The launcher's cards under it are neither drawn nor updated. P pushes the pause scene; Escape pops the lake, which goes back to the cards.

```cpp
void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
    if (in.pressed(neutrino::key::escape)) {
        neutrino::pop_scene();
        return;
    }
    const float seconds = dt.count();
    m_time += seconds;
    m_boat_x = std::fmod(m_boat_x + 25.0f * seconds, static_cast <float>(world_w));
    if (in.pressed(neutrino::key::p)) {
        neutrino::push_scene(std::make_unique <pause_scene>());
    }
}
```

`push_scene()` and `pop_scene()` (`<neutrino/scene/scene_stack.hh>`) are queued: the stack changes at the start of the next cycle, not on the line that calls them.

### Step 2: The pause stops the lake but lets it show

The pause scene says what it does to the scene below in `flags()`:

```cpp
// An overlay that stops the scenes below: drawn, but not updated. Without
// hides_below, they show under it.
[[nodiscard]] neutrino::scene_flags flags() const override {
    return neutrino::scene_flags::pauses_below;
}
```

| Flag | The scenes below |
|---|---|
| `hides_below` | are not drawn: this scene covers the screen |
| `pauses_below` | are not updated: their `fixed_update()` stops. Each gets `on_pause()` when it stops being updated and `on_resume()` when it starts again |
| `passes_input` | get the live input too; otherwise only the top scene does |

A scene's flags are read when it is pushed and must stay the same while it is on the stack.

**Paused, but drawn.** The lake's `render()` still runs every frame; only its `fixed_update()` stops. `m_time` and `m_boat_x` stand still, so every frame draws the same picture. A scene that draws only from the state its `fixed_update()` keeps freezes whole when it is paused.

**Input.** Only the top scene gets the input, so while the lake is paused, P and Escape reach the pause scene, which pops itself. A first Escape resumes the lake; a second leaves it.

```cpp
void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
    m_time += dt.count();
    if (in.pressed(neutrino::key::p) || in.pressed(neutrino::key::escape)) {
        neutrino::pop_scene();
    }
}
```

### Step 3: The veil

The pause scene has one on-demand layer, the veil: translucent black (alpha 170) over the whole screen, with PAUSED and a line that says how to resume.

```cpp
void render() override {
    if (neutrino::needs_redraw(m_veil)) {
        WITH_LAYER(m_veil) {
            neutrino::draw_rect_fill(screen, color{0, 0, 0, 170});
            neutrino::draw_text(point{screen_w / 2, 30}, "PAUSED", m_font,
                                {.color = text_on, .align = neutrino::text_align::center,
                                 .scale = 3.0f});
            neutrino::draw_text(point{screen_w / 2, 318}, "P OR ESC RESUMES", m_font,
                                {.color = text_key, .align = neutrino::text_align::center});
        }
    }
}
```

A scene's layers are combined onto its own picture, never onto the scenes below. So the pause scene cannot darken the lake with a `mul` layer. It dims it the way any overlay does: its picture, with the translucent veil in it, is blended over the lake's picture in the window.

### Step 4: The lake on a card

The pause scene's compositor draws the veil, then the lake's finished picture onto a card 400×225 units (0.625 of the screen), with a shadow and a frame, bobbing by a sine of the pause's own time:

```cpp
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
```

`c.below()` gives the pictures of the visible scenes below this one, bottom to top, leaving out those with nothing drawn: a span of `const texture*`. Here it holds one, the lake's. `draw_texture(*lake, card)` draws it stretched onto the card. The painter's draw functions in a compositor draw onto the scene's own picture, so the shadow, the frame and the card all end up in the pause scene's picture, over its veil.

The card bobs because the pause scene's own `fixed_update()` still runs and moves `m_time`: only the scenes below it are paused.

In the window, bottom to top:

| Picture | How it is drawn |
|---|---|
| The lake's | Copied as it is: the bottom scene drawn, as it has `hides_below` |
| The pause's | Blended over it: the veil dims the lake to about a third, and the card shows it whole and bright |

---

## The engine side

What happens in a frame with the pause on top:

- **Scenes are drawn bottom to top.** The engine draws from the topmost scene with `hides_below` upwards: here the lake and the pause; the cards below the lake are not drawn. Each visible scene renders, its compositor combines its layers into its picture, and only then does the scene above it render. While the pause scene's compositor runs, the lake's picture of this very frame is finished.
- **Then the pictures reach the window,** bottom to top: copied as they are if their scene has `hides_below`, blended over what is below otherwise.
- **`below()` is read-only and valid only during the compositor call.** A compositor sees other scenes only through their pictures, never through their layers.
- **Paused scenes still render.** `pauses_below` stops `fixed_update()`; `render()` and the compositor still run every frame.
- **Input stops at the top scene** unless it has `passes_input`, and never reaches a scene paused by `pauses_below`.

Try changing the pause scene's flags. With `hides_below` added, the lake is no longer drawn, `below()` is empty, and the veil lies on black. With `scene_flags::none`, the boat keeps sailing behind the veil and on the card.

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 11
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 11` opens this part at once, and Escape goes back to the launcher's cards.

| Key | Action |
|---|---|
| P | Pause the lake; P again resumes it |
| Escape | While paused, resume; otherwise back to the cards |

---

## Summary

- A pause menu is a scene of its own: `push_scene()` opens it over the game, `pop_scene()` closes it. Both are queued.
- `flags()` says what a scene does to those below: `pauses_below` stops their `fixed_update()` but lets them show; `hides_below` stops drawing them.
- A paused scene still renders, so a scene that draws only from its state freezes whole.
- Only the top scene gets the input, so the pause scene's keys never reach the game.
- In a compositor, `c.below()` gives the finished pictures of the visible scenes below, to draw with `draw_texture()`.
- An overlay dims what is below by blending its own translucent picture over it; its layers never reach the scenes below.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to **[Part 12: The Night Lake](./12-night-lake.md)**.
