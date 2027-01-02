---
sidebar_position: 9
title: "Part 9: Scrolling Layers"
description: The boat sails past mountains and hills that move at speeds of their own and never end — parallax scrolling done by a compositor of the scene's own, which draws each scenery layer in two wrapped parts with a style's source and destination.
---

# Part 9: Scrolling Layers

So far each layer was drawn whole, in place or moved by its style. A scene can also replace its **compositor**, the function that combines its layers, and draw them as it likes: a part of a layer here, another part there, a layer twice or not at all. In this part the boat sails on while the sky, the mountains and the hills scroll past at speeds of their own, each wrapping round so it never ends:

| Layer | Scrolls, when the world moves 100 units | Drawn |
|---|---|---|
| The sky and the lake | 5 | once; scrolled by the compositor |
| The mountains | 20 | once; scrolled by the compositor |
| The hills | 50 | once; scrolled by the compositor |
| The buoys | 100: the world itself | every frame, at new places |
| The boat | 0: the view follows it | every frame, in the middle |

The full source is `tutorials/drawing/09_scrolling_layers.cc`. Compositors are described on the [Compositor](../../concepts/drawing/compositor.md) concept page.

---

## The theory

### Parallax

From a moving train, the posts by the track rush past, the hills drift and the moon seems to stand still: the farther a thing is, the slower it crosses the view. Its speed on the screen is proportional to one over its distance. Games fake depth with this by sliding flat layers at different speeds. This is parallax scrolling, and each layer's speed is a **factor** of the world's: 0.05 for the sky, 0.2 for the mountains, 0.5 for the hills.

[Part 3](./03-camera-and-parallax.md) did the same with a camera and pictures drawn at world positions. Here the planes are layers drawn once, and only where each is copied changes.

### Wrapping

The layers are only as wide as the screen, yet they scroll for ever. A layer scrolled left by s units shows its columns s to W − 1 at the left of the screen, and its columns 0 to s − 1 after them. The picture repeats like a tile, and the scroll is taken modulo the width W:

```text
             the layer                                the screen
  0             s               W        0             W-s              W
  +-------------+---------------+        +---------------+-------------+
  |      A      |       B       |  -->   |       B       |      A      |
  +-------------+---------------+        +---------------+-------------+
```

A tile's left and right edges must match, or the seam shows. `night_lake.hh` draws its ridges as sums of sines whose periods divide the width, since sin(2πkx / W) has the same value at x = 0 and x = W, and draws a tree that crosses an edge on both sides.

---

## The mechanics

### Step 1: The layers and the compositor

Five layers, from the bottom up: the sky, the mountains and the hills, each on demand; the world, every frame, 320 × 180; the key bar, on demand. The constructor declares them and then replaces the compositor with `set_compositor`:

```cpp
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
```

A compositor is any function taking a `neutrino::composition&`. The engine calls it every frame after `render()`, with the scene's picture, its scene canvas, as the target. `c.draw_layer(id)` draws a layer with its own style, as the default compositor does; `c.draw_layer(id, style)` draws it with that style instead. A layer the compositor does not draw is not shown, so this one draws the world and the key bar too.

### Step 2: How far each layer has scrolled

`fixed_update()` keeps one number for the whole journey, `m_sailed`, in render units. Left and Right change the speed:

```cpp
if (in.held(neutrino::key::left)) {
    m_speed = std::max(-max_speed, m_speed - 120.0f * seconds);
}
if (in.held(neutrino::key::right)) {
    m_speed = std::min(max_speed, m_speed + 120.0f * seconds);
}
m_sailed += m_speed * seconds;
```

Each layer's scroll is that distance times its factor, wrapped to the screen's width:

```cpp
// How far a layer moving at @p factor of the world's speed has scrolled, wrapped to
// the screen's width: 0 <= result < screen_w.
[[nodiscard]] int scrolled(float factor) const {
    const int s = static_cast <int>(std::floor(m_sailed * factor));
    return ((s % screen_w) + screen_w) % screen_w;
}
```

The scroll is a whole number of render units, since the part it picks, a `rect`, holds whole numbers, so s is rounded down. The `%` of C++ keeps the sign of what it divides: sailing left makes s negative, and `((s % W) + W) % W` brings it back into 0 to W − 1.

### Step 3: Drawing a layer in two parts

```cpp
// Draws layer @p id scrolled left by @p s units, 0 <= s < screen_w, wrapped (THEORY:
// WRAPPING). A style given to draw_layer() is used instead of the layer's own; here it
// gives only which part of the layer is drawn (source) and where it lands (destination).
void draw_scrolled(neutrino::composition& c, neutrino::layer_id id, int s) {
    const int right_part = screen_w - s;
    // Its right part, from s to its edge, at the left of the screen...
    c.draw_layer(id, {.source = rect{s, 0, right_part, screen_h},
                      .destination = to_render_rect(rect{0, 0, right_part, screen_h})});
    // ...and its left part after it.
    if (s > 0) {
        c.draw_layer(id, {.source = rect{0, 0, s, screen_h},
                          .destination = to_render_rect(rect{right_part, 0, s, screen_h})});
    }
}
```

Two fields of a style pick the piece and its place:

- **`source`** is the part of the layer to draw, a `rect` of whole numbers: in render units for a layer that mirrors the picture, like everything drawn into it; in its own pixels for a layer with a size of its own. Unset: all of it.
- **`destination`** is where the part lands, in render units, stretched to fill it. It is a `render_rect`, of floats, so a part can also land at a fraction of a unit. Unset: in place for a layer that mirrors the scene canvas; a layer with a size of its own is stretched over the render area.

The scroll picks the source, so both rectangles are built from the same whole numbers: `to_render_rect` turns a `rect` into the `render_rect` a destination takes. Each part has the same size in both, so nothing is stretched. A style given to `draw_layer()` replaces the layer's own whole: the parts get the default blend, opacity and everything else.

### Step 4: The world

`render()` draws the three scenery layers and the key bar once, as in [part 6](./06-layers.md). The world layer is drawn every frame. The boat stays in the middle; the buoys pass it at the world's speed:

```cpp
// The boat stays in the middle; the buoys pass it at the world's own speed.
WITH_LAYER(m_world) {
    draw_buoys(m_sailed / 2.0f, m_time);
    draw_boat(world_w / 2, waterline + bob(m_time), m_speed < 0.0f ? -1 : 1);
}
```

`m_sailed` is in render units and the world layer in world pixels, two render units each, so the buoys move by half of it.

---

## The engine side

What a compositor of your own can rely on:

- **The composition is valid only during the call.** Keep nothing of it. Pushing a layer there fails: the layers are finished.
- **`draw_layer()` copies land in the scene canvas's own pixels**, with the screen's mapping and clip turned off, so a part drawn in place lands on exactly the pixels it came from. Free draw calls made in a compositor, such as a vignette or a debug overlay, are different: they draw onto the scene canvas with the default painter state, in render units, as they would in `render()`.
- **A layer with nothing to show** (an on-demand layer still needing its first draw) is skipped by `draw_layer`, as by the default compositor.
- **What it costs.** Each `draw_layer()` is one textured quad, a copy of part of a texture: six quads a frame scroll the three layers, where redrawing them would take thousands of lines. That is why the scenery is drawn into layers once.

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 9
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 9` opens this part at once, and Escape goes back to the launcher's cards.

| Key | Action |
|---|---|
| Left / Right | Sail slower or faster, to the left or the right |
| Escape | Back to the cards |

Things to try in the source:

- Give every layer the factor 1: the depth is gone, and it looks like a painted backdrop.
- Leave out the second `draw_layer()` in `draw_scrolled()`: a gap opens at the right and grows.
- Swap the factors of the mountains and the hills: the far ones move faster, and the picture looks wrong at once.

---

## Summary

- `set_compositor(f)` replaces the scene's compositor with any function taking a `composition&`; it runs after `render()`.
- `c.draw_layer(id)` draws a layer with its own style; `c.draw_layer(id, style)` with another. A layer the compositor does not draw is not shown.
- A style's `source` picks a part of the layer and its `destination` where the part lands.
- A layer as wide as the screen scrolls for ever when it is drawn in two parts, its scroll taken modulo the width.
- Parallax is each layer scrolled by its own factor of the world's movement.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to **[Part 10: Reflection and Haze](./10-reflection-and-haze.md)**.
