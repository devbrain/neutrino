---
sidebar_position: 10
title: "Part 10: Reflection and Haze"
description: The hills and the sky reflected in the lake, with ripples, and the land wavering in a heat haze — one scenery layer drawn again by the compositor, flipped, faded and shifted in strips two units high.
---

# Part 10: Reflection and Haze

In [part 9](./09-scrolling-layers.md) a compositor drew a layer in two parts to make it wrap. This part takes the idea further: the compositor draws the scenery layer again, in pieces. Flipped under the shore, a piece is the reflection in the lake. Cut into thin strips, each shifted sideways, the pieces become ripples, or the land wavering in a heat haze. Nothing is drawn into any layer again: the scenery is drawn once, and every effect is a way of copying it.

| Effect | What you see | Engine API |
|---|---|---|
| Still reflection | The band of scenery above the shore, upside down on the lake, faint and blue | `c.draw_layer(id, style)` with `source`, `destination`, `flip`, `opacity`, `tint` |
| Ripples | The same band in strips two units high, each shifted by a sine, fainter with depth | one `draw_layer` per strip |
| Heat haze | The land drawn again over itself in strips, each shifted sideways | `source` and `destination` |

The full source is `tutorials/drawing/10_reflection_and_haze.cc`. The scenery comes from `tutorials/drawing/common/night_lake.hh`, which parts 6 to 12 and 16 share. Compositors are described on the [Compositor](../../concepts/drawing/compositor.md) concept page, the fields of a style under [The style](../../concepts/drawing/layers.md#the-style) on the Layers page.

---

## The theory

### Still water is a mirror

Seen from the shore, a point some distance above the waterline shows the same distance below it: the reflection is the picture flipped about the shoreline.

It is fainter than what it reflects. Water reflects part of the light and lets the rest in, and the part it reflects grows as you look across it at a flatter angle (Fresnel's law). Near the far shore you look across the water and see a strong reflection; close to you, looking down into it, a weak one. On the screen the reflection therefore fades towards the bottom. The water also tints it.

### Ripples

Ripples break the mirror into horizontal bands, each pushed sideways a little. Near waves look bigger, so the push grows towards the bottom of the screen. A sine of the depth `d` below the shore and the time `t`,

```text
shift = A(d) × sin(2.4 t + 0.25 d)
```

makes waves that run down the lake. Here the reach `A(d)` grows from 0.5 units at the shore to 4 at the bottom.

### Heat haze

Air of uneven temperature bends light unevenly, so what is behind it wavers. Each row of the picture seems pushed sideways, by an amount that changes from row to row and from moment to moment:

```text
shift = 2.5 × sin(6 t + 0.15 y)
```

Both effects are an old trick of 8- and 16-bit machines and of the demoscene: change the horizontal scroll on every scanline (raster effects; the SNES did it with HDMA). Here a scanline is a strip two render units high, drawn as one piece of a layer.

---

## The mechanics

### Step 1: The scenery, drawn once

The scene declares two on-demand layers: the scenery, and the bar with the keys. Both are drawn once and kept. The compositor, set in the constructor, decides what is shown: the scenery whole, then the haze and the reflection over it, then the keys.

```cpp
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
```

`render()` draws a layer only when `needs_redraw()` says it must be drawn in full: it was never drawn, or its contents were lost to a resize, a change of logical presentation or a device reset.

```cpp
void render() override {
    if (neutrino::needs_redraw(m_scenery)) {
        WITH_LAYER(m_scenery) {
            draw_scenery();
        }
    }
    if (neutrino::needs_redraw(m_keys)) {
        WITH_LAYER(m_keys) {
            draw_key_bar(m_font, "1 REFLECTION   2 RIPPLES   3 HAZE   ESC BACK");
        }
    }
}
```

`fixed_update()` only counts the time, flips the three toggles and goes back to the cards on Escape. All the motion is computed in the compositor from `m_time`.

### Step 2: The still reflection

The lake is 110 units high (`lake_h = screen_h - horizon`). The reflection is the band of scenery just above the shore, as high as the lake, drawn onto the lake upside down:

```text
         source (rows 140-249)                destination (rows 250-359)
  140 +----------------------+           250 +----------------------+
      | band, right way up   |  flipped      | band, upside down    |
  250 +----------------------+  ------->  360 +----------------------+
           the shore                              the bottom
```

One call draws it. The style names the piece of the layer (`source`), where it lands (`destination`), and how it looks:

```cpp
void draw_still_reflection(neutrino::composition& c) const {
    c.draw_layer(m_scenery, {.opacity = 0.35f,
                             .tint = water_tint,
                             .flip = neutrino::flip_mode::vertical,
                             .source = rect{0, horizon - lake_h, screen_w, lake_h},
                             .destination = to_render_rect(rect{0, horizon, screen_w, lake_h})});
}
```

- `flip_mode::vertical` turns the piece upside down inside its own rectangle. The flip does not move it, so the row at the shore lands at the shore.
- `opacity` 0.35 makes it faint. With the default blend it scales colour and alpha alike.
- `tint` multiplies the colour. `water_tint` is (170, 200, 255): it keeps the blue and takes away some red and green.
- `source` is a `rect`, of whole numbers; `destination` is a `render_rect`, of floats. `to_render_rect` turns a `rect` into a `render_rect`, so both are written with the same whole numbers.

Take the flip out and the lake repeats the band the right way up, with a seam at the shore.

### Step 3: The ripples

The rippling reflection is the same band, in strips two units high. The strip at depth `d` below the shore (destination rows `250 + d` and `251 + d`) is the strip as far above it (source rows `248 - d` and `249 - d`), flipped. Strips taken in reverse order and each flipped give exactly the mirror of the band, whatever their height; thin strips are what let each have a shift and an opacity of its own.

```cpp
void draw_rippling_reflection(neutrino::composition& c) const {
    for (int d = 0; d < lake_h; d += 2) {
        const float depth = static_cast <float>(d) / static_cast <float>(lake_h); // 0 → 1
        const float swing = 0.5f + 3.5f * depth;            // deeper, wider ripples
        const int shift = static_cast <int>(std::lround(swing * std::sin(m_time * 2.4f + static_cast <float>(d) * 0.25f)));
        c.draw_layer(m_scenery, {.opacity = 0.45f - 0.3f * depth,
                                 .tint = water_tint,
                                 .flip = neutrino::flip_mode::vertical,
                                 .source = rect{0, horizon - d - 2, screen_w, 2},
                                 .destination = to_render_rect(rect{shift, horizon + d, screen_w, 2})});
    }
}
```

The opacity goes from 0.45 at the shore to 0.15 at the bottom, so the reflection fades as the theory says. Make the strips 10 units high and the mirror stays exact, but the ripples turn blocky. That takes three changes together: the loop's step (`d += 10`), the height of both rectangles, and the source's top, `horizon - d - 2`, which becomes `horizon - d - 10`. The source must start one strip height above the shore, or the strips no longer mirror the band.

### Step 4: The heat haze

The haze is the land from row 120 down to the shore drawn again over itself, in strips two units high, each shifted sideways by the sine of its row:

```cpp
void draw_haze(neutrino::composition& c) const {
    for (int y = haze_top; y < horizon; y += 2) {
        const int shift = static_cast <int>(std::lround(2.5f * std::sin(m_time * 6.0f + static_cast <float>(y) * 0.15f)));
        c.draw_layer(m_scenery, {.source = rect{0, y, screen_w, 2},
                                 .destination = to_render_rect(rect{shift, y, screen_w, 2})});
    }
}
```

A strip that moves away from an edge of the screen leaves a gap a few units wide there. The compositor drew the scenery whole before the haze, so that copy fills the gap. Raise the 2.5 to 8 and the land swims.

The order of the haze and the reflection does not matter. Both read the scenery layer's texture, never what the compositor has already drawn, and their rows do not overlap: the haze covers rows 120 to 249, the reflection rows 250 to 359. Whichever is drawn first, the reflection shows the land without the haze.

---

## The engine side

What happens when the compositor draws a piece of a layer:

- **A style given to `draw_layer()` is used instead of the layer's own.** What it leaves out takes the default: the normal blend, no offset, no scale. The layer's own style is not consulted.
- **The pieces read the layer's texture and never change it.** With the ripples and the haze on, a frame draws about 120 quads, each a copy of part of one texture.
- **Units.** This scenery layer has no size of its own: it mirrors the screen, so `source` is in render units, as is everything drawn into it. A layer with a size of its own takes `source` in its own pixels ([part 12](./12-night-lake.md) draws one like that); `destination` is always in render units.
- **Whole units.** A destination is a `render_rect` of floats and could place a piece at a fraction of a unit. This part rounds every shift with `std::lround` and builds each destination from whole numbers, so the pieces land on whole render units. At the launcher's starting size one unit is two window pixels, so a strip two units high is four rows of pixels.
- **Checks when the layer is combined:** a `source` has area and lies inside the layer. A diagonal flip is refused.

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 10
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 10` opens this part at once, and Escape goes back to the launcher's cards.

| Key | Action |
|---|---|
| 1 | The reflection on and off |
| 2 | Ripples on and off: the rippling reflection or the still one |
| 3 | The heat haze on and off |
| Escape | Back to the cards |

---

## Summary

- A compositor can draw a layer more than once, and only part of it: `c.draw_layer(id, style)` with a `source` and a `destination`.
- A reflection is a piece flipped vertically under the shore, faded with `opacity` and coloured with `tint`. Thin strips in reverse order, each flipped, give the same mirror and let each strip ripple on its own.
- A heat haze is the picture drawn again over itself in strips, each shifted by a sine of its row and the time. The whole picture drawn first fills the gaps at the edges.
- The style given to `draw_layer()` replaces the layer's own; what it leaves out takes the default.
- Nothing is redrawn into the layer: the scenery is drawn once, and the effects only copy it.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to **[Part 11: A Pause Overlay](./11-pause-overlay.md)**.
