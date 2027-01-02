---
sidebar_position: 6
title: "Part 6: Layers"
description: A night lake drawn into three declared layers — scenery drawn once and kept, a boat redrawn every frame in a 320×180 resolution of its own, and a HUD redrawn only when what it shows changes — with declare_layer, WITH_LAYER, needs_redraw and clear.
---

# Part 6: Layers

Every draw call in neutrino renders when it is called. A scene that declares no layers draws straight onto its picture, which is cleared every frame, so everything on screen is drawn again every frame. That is simple, and enough until a scene wants to keep a picture, draw part of it at another resolution, or move one part and not the rest. Those are what **layers** are for. In this part you draw a night lake into three of them:

| Layer | What it holds | When it is drawn |
|---|---|---|
| `m_scenery` | The sky, stars, moon, mountains and hills: a few thousand lines and rectangles | Once, and again only if the layer loses its picture |
| `m_world` | The boat, sailing and bobbing on the water | Every frame, in 320 × 180 pixels of its own |
| `m_hud` | The speed, the number of times the HUD was drawn, and the key bar | Only when the speed it shows changes |

The full source is `tutorials/drawing/06_layers.cc`. The pictures themselves (the scenery, the boat, the key bar) are plain primitives in `tutorials/drawing/common/night_lake.hh`, shared by parts 6 to 12 and 16, so each part shows only what it teaches. Layers are described on the [Layers](../../concepts/drawing/layers.md) concept page.

---

## The theory

### Why draw into layers

A scene without layers has to draw everything again every frame, because the screen is cleared every frame. Four things are hard that way:

- **Keeping a picture.** Scenery that costs a lot to draw and never changes, or a HUD that changes once in a while, is drawn again every frame.
- **Another resolution.** A pixel-art world at 320 × 180 under text at 640 × 360.
- **Moving one part.** A shake that leaves the HUD still ([part 8](./08-shake-and-transitions.md)), light that adds to what is below ([part 7](./07-blend-modes.md)).
- **An order that is not the code's.** The HUD on top even when it is drawn first.

Paint programs and game engines answer all four the same way. A **layer** is a picture off the screen, a texture that can be drawn into. Each layer is drawn into on its own, and then the layers are combined, bottom to top, into the scene's picture. Combining is compositing, and what does it is the scene's **compositor**:

```text
       layers (textures)                          the scene's picture

    3  [ HUD            ] ---.
    2  [ world, 320x180 ] ---+---> compositor ---> [ scene canvas ] ---> window
    1  [ scenery        ] ---'
```

### Every frame or on demand

A layer is either redrawn every frame or kept between frames:

| | `every_frame` (the default) | `on_demand` |
|---|---|---|
| At its first push in a frame | it is cleared | it keeps what it had; new draws add to it |
| In a frame that does not push it | nothing of it shows | its old contents show |
| It is emptied | every frame | by `clear()` only |
| Its texture | goes back to the engine's pool in a frame that does not push it | is kept |

An on-demand layer can lose its picture: the window is resized (for a layer as big as the screen), or the GPU loses its render targets. `needs_redraw(id)` says so. It is true while the layer holds nothing its owner drew: in its first frame, and after such a loss. Until the layer is drawn again it is not combined, so you see nothing rather than stale pixels.

### A resolution of its own

A layer with no size of its own mirrors the scene's picture. It has the pixel size of the window, 1280 × 720 here for the 640 × 360 screen scaled twice, and the same mapping of render units, so a rectangle drawn into it lands where it would on the screen. It follows the window through resizes.

A layer with a size of its own is drawn into in its own pixels: `(0, 0)` to `(319, 179)` for the world here. When the layers are combined it is stretched over the render area, the screen without the letterbox bars. One world pixel then covers 2 × 2 render units, so the boat looks chunky next to the finer scenery, and it moves in whole world pixels: steps of two render units. Textures are nearest-filtered, so a world pixel becomes a crisp block of window pixels, not a blur.

---

## The mechanics

### Step 1: Declare the layers

Layers are declared in the scene's constructor, with `declare_layer`. Each call adds a layer above the ones declared before it and returns its `layer_id`. The declaration order is the order the layers are combined in, whatever order the code draws them in.

The calls here are member initialisers, and C++ runs member initialisers in the order the members are declared in the class, not in the order of the initialiser list. So it is the order of the `layer_id` members (`m_scenery`, `m_world`, `m_hud`) that stacks the layers. Keep the list in the same order; compilers warn when it differs:

```cpp
layers_scene()
    // Each layer_settings field has a default: a layer as big as the screen,
    // cleared every frame, drawn as it is.
    : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
      m_world(declare_layer({.size = neutrino::dim{world_w, world_h}})),
      m_hud(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
}
```

`layer_settings` has three fields, each with a default:

- **`size`**: unset, the layer mirrors the scene's picture; set, the layer has that many pixels.
- **`redraw`**: `every_frame` or `on_demand`.
- **`style`**: how the layer is drawn when it is combined. Parts 7 and 8 use it.

Declaring takes no texture yet. A layer takes one from the engine's texture pool at its first push.

The first `declare_layer` also makes a hidden **base layer** under all the others. Drawing with no layer pushed goes there. This scene draws nothing on it.

### Step 2: The scenery, drawn once

`render()` draws the scenery only when the layer needs it:

```cpp
// On demand: drawn the first time, and after that only if the layer lost it.
if (neutrino::needs_redraw(m_scenery)) {
    WITH_LAYER(m_scenery) {
        draw_scenery();
    }
}
```

`WITH_LAYER(id) { ... }` pushes the layer for the block: every draw inside goes into it, and the layer is popped when the block ends, also by `return` or an exception. It is `push_layer(id)` and `pop_layer()` as a block. In every frame after the first, the block does not run, and the compositor copies the kept texture: one textured quad instead of thousands of lines.

### Step 3: The boat, every frame, in its own pixels

The boat moves, so its layer is an every-frame layer. It is cleared at its first push in a frame, so nothing of the last frame's boat is left:

```cpp
// Every frame: the layer is cleared at its first push, so it holds this frame's
// boat only. What is drawn into it is in its own pixels, 320x180.
WITH_LAYER(m_world) {
    draw_boat(static_cast <int>(m_boat_x), waterline + bob(m_time), m_speed < 0.0f ? -1 : 1);
}
```

`m_boat_x` and `waterline` are in world pixels: `night_lake.hh` draws the boat in the pixels of a 320 × 180 layer.

### Step 4: The HUD, redrawn when it changes

The HUD shows the speed as text. It is an on-demand layer, redrawn only when the speed shown changes, or when the layer lost its picture:

```cpp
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
        draw_key_bar(m_font, "LEFT/RIGHT SAIL   ESC BACK");
    }
}
```

An on-demand layer keeps everything drawn into it, so `clear()` empties it to transparent before the new text goes in. Without it, each new speed would be drawn over the old ones. `clear()` clears whatever the draws land on at the call, here the layer pushed; `clear(color)` fills it with a colour instead, every pixel taking the colour and its alpha, with no blending.

`draw_text` draws each letter as a quad from the font's atlas. The font is the 8 × 8 BIOS font, held by the scene, so it is registered while the scene lives:

```cpp
neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
```

While Left or Right is held, the whole-number speed the HUD shows changes about sixty times a second, and the HUD is redrawn each time. Once the speed reaches its limit, ±60, holding the key changes nothing more and the HUD is not redrawn; nor is it while no key is held. `HUD DRAWN` counts the redraws.

### Step 5: Sailing

`fixed_update()` changes the state and draws nothing. Left and Right change the speed, and the boat crosses the world and comes back at the other side:

```cpp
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
```

---

## The engine side

What happens to the layers each frame:

- **Pushing a layer switches the GPU's render target**, which flushes the renderer's queue of draws. Push each layer once a frame. Pushes nest, and they never change the order the layers are combined in.
- **A push does not touch the painter state.** The draw colour, blend, line style and clip stay as they were: a layer is where draws go, the state how ([The painter state](../../concepts/drawing/painter.md#the-painter-state)).
- **Every push is popped before `render()` returns.** `WITH_LAYER` and `scoped_layer` do it for you; a frame left with a layer pushed fails, naming it.
- **After `render()`, the compositor runs.** This scene keeps the default one: each layer that has something to show (pushed this frame, or on demand and not needing a redraw), in declaration order, with its own style. Then the scene's picture is copied into the window.
- **What a layer costs**: its texture, 1280 × 720 × 4 bytes (3.5 MB) for a layer that mirrors the picture, 320 × 180 × 4 (225 KB) for the world; and one textured quad a frame to combine it.

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 6
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 6` opens this part at once, and Escape goes back to the launcher's cards.

| Key | Action |
|---|---|
| Left / Right | Sail slower or faster, to the left or the right |
| Escape | Back to the cards |

Things to try in the source:

- Resize the window: the scenery and the HUD are drawn again, and `HUD DRAWN` goes up.
- Remove the `clear()` from the HUD: each new speed is drawn over the old ones.
- Make `m_scenery` an every-frame layer: `needs_redraw()` is then always false, the layer is never pushed, and the scenery never shows.

---

## Summary

- `declare_layer(settings)` in the scene's constructor adds a layer above the ones before it. The declaration order is the order on screen; called from member initialisers, that is the order the `layer_id` members are declared in.
- `WITH_LAYER(id) { ... }` draws into a layer; `push_layer` / `pop_layer` and `scoped_layer` do the same.
- An `every_frame` layer is cleared at its first push each frame. An `on_demand` layer keeps its picture; draw it when `needs_redraw(id)` says so, and empty it with `clear()`, or fill it with `clear(color)`, before drawing it again.
- A layer with a `size` of its own is drawn into in its own pixels and stretched over the render area when it is combined.
- After `render()`, the default compositor combines the layers in declaration order.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to **[Part 7: Blend Modes and Trails](./07-blend-modes.md)**.
