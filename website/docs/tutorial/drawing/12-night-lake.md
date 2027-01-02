---
sidebar_position: 12
title: "Part 12: The Night Lake"
description: Parts 6 to 11 together in one scene with one compositor — eight layers, parallax that wraps, reflections and haze in strips, glowing trails, a sunset and a vignette, a shake and two transitions that move a thousand pieces as one picture, and a pause overlay.
---

# Part 12: The Night Lake

Parts 6 to 11 each showed one layer technique on its own. This part puts them together in one scene, with one compositor:

| From | What it adds to the lake |
|---|---|
| [Part 6: Layers](./06-layers.md) | The boat and the buoys on a 320×180 world layer, under a full-resolution HUD that is redrawn only when a toggle changes |
| [Part 7: Blend Modes and Trails](./07-blend-modes.md) | Fireflies leaving trails on an `add` layer; a `mod` layer for a sunset and a `mul` layer for a vignette, each fading through its opacity |
| [Part 8: Shake and Transitions](./08-shake-and-transitions.md) | A hit that shakes and reddens the picture; transitions that shrink it like an old TV or spin it |
| [Part 9: Scrolling Layers](./09-scrolling-layers.md) | The sky, the mountains and the hills scrolling at three speeds and wrapping |
| [Part 10: Reflection and Haze](./10-reflection-and-haze.md) | The scenery and the boat reflected in the lake, rippling, and the land wavering in a heat haze |
| [Part 11: A Pause Overlay](./11-pause-overlay.md) | P pushes the pause overlay, which shows the frozen lake on a card |

Each effect is explained in its own part. This page explains what is new when they meet: one picture, drawn in hundreds of pieces, must still shake, shrink and turn as one.

The full source is `tutorials/drawing/12_night_lake.cc`, with the pictures in `tutorials/drawing/common/night_lake.hh`. The layers and the compositor are described on the [Layers](../../concepts/drawing/layers.md) and [Compositor](../../concepts/drawing/compositor.md) concept pages.

---

## The theory

### Moving a picture drawn in pieces

In part 8 each layer is drawn whole, as one quad, and the shake and the transitions move that quad. Here a layer is drawn in pieces: a scrolled layer in two parts (part 9), a reflection or a haze in strips two units high (part 10). Each piece is a quad of its own. A transform given to each piece about its own centre would scatter the picture: every strip would shrink towards its own middle and turn about it, like the slats of a blind.

All the pieces must be moved by one transform, about one point of the screen. Scaling and turning about a common pivot `c`, then moving by a common offset `o`,

```text
p' = c + R(r) × S(s) × (p - c) + o
```

is one map of the whole screen. Applied to every point of every piece, it puts the pieces back together as one picture, moved. Two pieces that met before still meet after.

```text
     before: two pieces          after: scaled by 1/2 about c, together
  +---------+---------+
  |    A    |    B    |               +----+----+
  |       c |         |               | A  c B  |
  +---------+---------+               +----+----+
```

That map is a camera: what a game's view does to the world, applied when the pieces are drawn rather than when they are made.

The colour is the same story. A flash must tint every piece, including the reflection strips that already have a blue tint of their own. Tints multiply, so a strip's tint becomes its own times the camera's.

### The order of the layers

The layers form a small pipeline, the one most 2D games use:

```text
scene (scenery, reflections, world)  ->  light (add)  ->  colour grade (mod)
                                     ->  vignette (mul)  ->  HUD
```

The grade colours the light too, the vignette darkens everything, and the HUD, drawn last and outside the camera, keeps its colours and its place.

---

## The mechanics

### Step 1: Eight layers

The scene declares its layers in the order they stack, bottom to top:

| | Layer | Redraw | Blend | What it holds |
|---|---|---|---|---|
| 1 | `m_far` | on demand | | the sky and the lake, scrolled at 0.05 |
| 2 | `m_mid` | on demand | | the mountains, scrolled at 0.2 |
| 3 | `m_near` | on demand | | the hills, scrolled at 0.5 |
| 4 | `m_world` | every frame, 320×180 | | the buoys and the boat |
| 5 | `m_sparks` | on demand | `add` | the fireflies; faded, not cleared |
| 6 | `m_sunset` | on demand | `mod` | drawn once; faded in and out |
| 7 | `m_vignette` | on demand | `mul` | drawn once; faded in and out |
| 8 | `m_hud` | on demand | | the keys, each toggle bright when on |

```cpp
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
```

The vignette starts switched on, so it fades in as the scene opens.

### Step 2: The state, one small struct per effect

Each effect keeps its own state. Four of them move it on in an `update()`, called every fixed step: `voyage` (the boat's speed and the distance sailed), `hit` (the time left and this step's offset), `transition` (the time into it, and whether it is a TV off or a spin) and `fader` (the sunset's and the vignette's opacity). `trails` has no `update()`: it holds whether the trails are on and when the sparks were last faded, and its `fade()` is called from `render()`, with the sparks' layer pushed, because fading draws into that layer; it sets `faded_at` from `m_time`. `fixed_update()` turns the keys into calls on them, then updates the four:

```cpp
if (in.pressed(neutrino::key::num_1)) {
    m_hit.start();
}
if (in.pressed(neutrino::key::num_2)) {
    toggle(m_reflection);
}
// ... keys 3 to 6 toggle the haze, the trails, the sunset and the vignette ...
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
```

`toggle()` flips a flag and marks the HUD to be drawn again, so the HUD shows the new state.

Left and Right do not move the boat; they change its speed, and the voyage turns the speed into a scroll for each layer, wrapped to the screen's width:

```cpp
// How far a layer moving at @p factor of the world's speed has scrolled, in render
// units (two per world pixel), wrapped: 0 <= result < screen_w.
[[nodiscard]] int scroll(float factor) const {
    const int s = static_cast <int>(std::floor(sailed * 2.0f * factor));
    return ((s % screen_w) + screen_w) % screen_w;
}
```

A transition runs out for 0.7 s, holds for 0.25 s and comes back in 0.7 s. Its `progress()` is the shape of that: 0 when there is none, 0 to 1 with a smooth start and end, a pause at 1, then 1 back to 0. `start()` does nothing while one runs, and alternates between the TV and the spin.

A fader moves its opacity towards 1 or 0 by 1.2 a second:

```cpp
void update(float seconds) {
    const float step = 1.2f * seconds;
    level += std::clamp((on ? 1.0f : 0.0f) - level, -step, step);
}
```

### Step 3: render() draws little

```cpp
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
```

- The five pictures that never change are drawn once, by `keep()`, and again only if a layer's contents are lost:

  ```cpp
  // Draws an on-demand layer that never changes: once, and again only if it was lost.
  void keep(layer_id id, void (*draw)()) {
      if (neutrino::needs_redraw(id)) {
          WITH_LAYER(id) {
              draw();
          }
      }
  }
  ```

- The world layer is every-frame: cleared at its push and drawn again. The boat stays in the middle (`world_w / 2`), facing the way it sails; the buoys and the scenery move past it.
- The sparks layer is on demand, so it keeps what was drawn into it. With the trails on, `trails::fade()` darkens it with a translucent black rectangle every 0.06 s instead of clearing it, so each firefly leaves a fading trail, as in part 7. With the trails off, or when the layer was lost, it clears it:

  ```cpp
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
  ```

- The HUD is drawn when a toggle changed it. `clear()` empties the on-demand layer before it is drawn again.

### Step 4: A camera for the pieces

The compositor starts each frame from a camera: the hit's offset and tint, the transition's scale, angle and pivot. This is a struct of the tutorial's own, not `neutrino::camera`: it moves layer pieces, not draws at world positions.

```cpp
// What moves the whole picture in a frame: the hit's shake and flash, the transition's
// scale and turn.
struct camera {
    neutrino::render_delta offset{};
    color tint{neutrino::colors::white};
    neutrino::layer_scale scale{};
    float rotation{0.0f};
    neutrino::render_pos pivot{screen_w / 2, screen_h / 2};

    // @p s, a style that gives a piece of a layer and where it lands (source and
    // destination), moved by the camera (IN NEUTRINO). A style's pivot is measured from
    // its destination's corner, so each piece gets the camera's pivot from its own
    // corner: then the pieces turn and scale about the same point, as one picture.
    [[nodiscard]] layer_style moved(layer_style s) const {
        const neutrino::render_rect& dest = s.destination.value();
        s.offset += offset;
        s.tint = modulate(s.tint, tint);
        s.scale = scale;
        s.rotation_degrees = rotation;
        s.pivot = pivot - neutrino::render_pos{dest.x, dest.y};
        return s;
    }
};
```

`moved()` turns the style of one piece into the style of that piece moved by the camera:

| Field | Becomes |
|---|---|
| `offset` | the piece's own offset plus the camera's |
| `tint` | the piece's own tint times the camera's (`modulate()`) |
| `scale`, `rotation_degrees` | the camera's |
| `pivot` | the camera's pivot minus the top-left of the piece's destination |

The last line is the whole trick. A `layer_style`'s `pivot` is measured, in render units, from the top-left of the rectangle the piece is drawn onto: its `destination`. Every piece has a different destination, so each gets its own pivot, and all of them name the same point of the screen. That is why `moved()` needs a destination: even a layer drawn whole names one, `whole_screen`:

```cpp
// Where a layer drawn whole lands: a destination is a render_rect, floats.
constexpr neutrino::render_rect whole_screen = to_render_rect(screen);
```

`screen` is the screen's `rect`, of whole numbers, and `to_render_rect` turns it into the `render_rect` a destination takes. The camera is in render units and floats as well: its `offset` is a `render_delta`, a distance, and its `pivot` a `render_pos`, a point of the screen. One position minus another is the `render_delta` between them, the type of a style's `pivot`.

Delete the pivot line and press T. The first T is a TV off, which only scales: each piece squashes towards its own centre, and the picture falls apart into slats. Press T again for a spin, the only transition that turns (`camera_of` sets a rotation only `if (t.spin)`): each piece now also turns about its own centre.

`camera_of()` builds the camera of a frame:

```cpp
[[nodiscard]] camera camera_of(const hit& h, const transition& t) {
    camera cam;
    cam.offset = h.offset;
    cam.tint = h.tint();
    const float p = t.progress();
    if (t.spin) {
        cam.scale = neutrino::layer_scale{1.0f - p};
        cam.rotation = 540.0f * p;
        cam.pivot = neutrino::render_pos{screen_w / 2, 2 * (waterline - 12)}; // the boat's sail
    } else {
        const float collapse = std::min(p / 0.6f, 1.0f);
        const float shrink = std::clamp((p - 0.6f) / 0.4f, 0.0f, 1.0f);
        cam.scale = neutrino::layer_scale{1.0f - shrink, 1.0f - 0.994f * collapse};
    }
    return cam;
}
```

The spin shrinks the picture to nothing while turning it one and a half times about the boat's sail. The TV off first squashes the picture into a thin line across the middle of the screen, then shrinks the line to a point. `layer_scale` takes one factor for both axes or one per axis; a scale of 0 hides a piece. The hit shakes the picture by a random offset that shrinks over 0.45 s, and its tint flashes red in the first 0.18 s.

### Step 5: Pieces of a scrolled layer

A scrolled layer is drawn in two parts, as in part 9: the part right of the scroll at the left of the screen, and the part left of it after that. `band` names the fields of a strip of rows, and `draw_band()` draws it in its two parts, each through the camera. A piece's look (blend, opacity, tint, flip) comes in as a style; `draw_band()` adds the source and the destination of each part.

```cpp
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
    look.destination = to_render_rect(rect{b.shift, b.to_y, right_part, b.rows});
    c.draw_layer(id, cam.moved(look));
    if (b.scroll > 0) {
        look.source = rect{0, b.from_y, b.scroll, b.rows};
        look.destination = to_render_rect(rect{b.shift + right_part, b.to_y, b.scroll, b.rows});
        c.draw_layer(id, cam.moved(look));
    }
}
```

The reflections all share one look, a function of the depth below the shore, as in part 10:

```cpp
// How a reflection @p d units below the shore looks: flipped, fainter the deeper, bluer.
[[nodiscard]] layer_style water_look(int d) {
    const float depth = static_cast <float>(d) / static_cast <float>(lake_h);
    return layer_style{.opacity = 0.45f - 0.3f * depth, .tint = water_tint, .flip = neutrino::flip_mode::vertical};
}
```

### Step 6: The compositor

`compose()` draws every piece through the frame's camera, in the order of the pipeline:

```cpp
void compose(composition& c) const {
    const camera cam = camera_of(m_hit, m_transition);
    draw_scenery(c, cam);
    if (m_reflection) {
        draw_scenery_reflection(c, cam);
        draw_world_reflection(c, cam);
    }
    draw_world(c, cam);
    c.draw_layer(m_sparks, cam.moved({.blend = neutrino::blend_mode::add, .destination = whole_screen}));
    if (m_sunset_fade.level > 0.0f) {
        c.draw_layer(m_sunset, cam.moved({.blend = neutrino::blend_mode::mod,
                                          .opacity = m_sunset_fade.level, .destination = whole_screen}));
    }
    if (m_vignette_fade.level > 0.0f) {
        c.draw_layer(m_vignette, cam.moved({.blend = neutrino::blend_mode::mul,
                                            .opacity = m_vignette_fade.level,
                                            .destination = whole_screen}));
    }
    c.draw_layer(m_hud);                        // as it is: it neither shakes nor turns
}
```

1. **The scenery.** The sky and the lake in two parts. The mountains and the hills in two parts each, or, with the haze on, in strips two units high, each shifted by the haze's sine and each in two parts:

   ```cpp
   for (int y = 0; y < horizon; y += 2) {
       const int shift = haze_shift(y);
       draw_band(c, m_mid, {.scroll = mid, .from_y = y, .rows = 2, .to_y = y, .shift = shift}, cam);
       draw_band(c, m_near, {.scroll = near, .from_y = y, .rows = 2, .to_y = y, .shift = shift}, cam);
   }
   ```

2. **The reflections,** if they are on. First the three scenery layers in flipped strips under the shore: the strip `d` units below the shore is the strip as far above it, each with `water_look(d)` and the ripple of its depth. Then the world, a row of its pixels at a time, mirrored about the waterline:

   ```cpp
   void draw_world_reflection(composition& c, const camera& cam) const {
       for (int row = 0; waterline + row < world_h; ++row) {
           const int to_y = 2 * (waterline + row);
           const int d = to_y - horizon;
           layer_style look = water_look(d);
           look.source = rect{0, waterline - 1 - row, world_w, 1};
           look.destination = to_render_rect(rect{ripple(d), to_y, screen_w, 2});
           c.draw_layer(m_world, cam.moved(look));
       }
   }
   ```

   World row `waterline - 1 - row` lands on screen rows `2 × (waterline + row)` and the one below, `d` units under the shore, with the opacity and the ripple of that depth, so the boat's reflection matches the scenery's around it. The reflections are drawn before the world, so the boat floats over them.

3. **The world:** whole, stretched over the screen, or with the haze a row of its pixels at a time, each shifted.

4. **The light and the grade:** the sparks (`add`), then the sunset (`mod`) and the vignette (`mul`), the last two only while their opacity is above 0. Draw the sunset before the sparks and the fireflies keep their green in the orange light.

5. **The HUD,** as it is: not through the camera, so it neither shakes nor turns. Draw it with `c.draw_layer(m_hud, cam.moved({.destination = whole_screen}))` instead and it shakes and spins with the picture.

A frame draws about ten quads with everything off, and about a thousand with the haze and the reflections on: 500 for the hazed scenery, 380 for the reflections, 180 for the hazed world. Each is a copy of part of a texture, and nothing is drawn into the layers again. Turn on the haze and the reflections, press T, and the thousand pieces move as one picture.

### Step 7: The HUD

The HUD shows two rows of keys, centred. A toggle is bright when it is on and dim when it is off; an action is in the plain key colour. `measure()` gives a text's size, and `draw_text()` returns the rectangle it drew into, so each row is measured first and then drawn item by item:

```cpp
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
```

### The pause

P pushes the same `pause_scene` as [part 11](./11-pause-overlay.md): `pauses_below`, a translucent veil, and the lake's picture from `c.below()` on a bobbing card. Because the lake's state moves in `fixed_update()`, which the pause stops, the whole lake freezes: the boat, the scroll, the fireflies, a running shake or transition. The trails' `fade()` still runs in `render()`, but it measures time by `m_time`, which has stopped, so it fades no further.

---

## The engine side

What this scene relies on when its compositor runs:

- **A style given to `draw_layer()` replaces the layer's own.** The blends declared on `m_sparks`, `m_sunset` and `m_vignette` are therefore not what combines them here: `compose()` passes them again. The layer's own blend still matters: the default compositor would use it, and it picks the layer's clear colour (opaque white for `mod`). That is the blend in the layer's style when it is cleared, `style_of(id).blend`, which is the declared one unless the scene changes it.
- **Units.** `m_far`, `m_mid` and `m_near` mirror the screen, so their source rectangles are in render units. `m_world` has a size of its own, so its source rows are in its own pixels (`rect{0, row, world_w, 1}`), while every destination is in render units: two rows of the screen per world row.
- **A pivot is measured from the destination's top-left;** unset, it is the destination's centre. This is what `camera::moved()` uses to give every piece the same point of the screen.
- **Skipping.** A layer at opacity 0 would still be combined by the default compositor (part 7). `compose()` leaves out the sunset and the vignette while their fader is at 0: a compositor of your own decides what is drawn at all.
- **`compose()` is `const`.** A compositor reads the scene's state and draws; it changes nothing. The state moves in `fixed_update()`, at a fixed rate. The one thing `render()` records is the trails' `faded_at`, because fading draws into a layer, and it takes the time from `m_time`, which only `fixed_update()` moves. That is also why the pause freezes the whole lake.

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 12
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 12` opens this part at once, and Escape goes back to the launcher's cards.

| Key | Action |
|---|---|
| 1 | A hit: the picture shakes and flashes red |
| 2 | The reflections on and off |
| 3 | The heat haze on and off |
| 4 | The fireflies' trails on and off |
| 5 | The sunset in and out |
| 6 | The vignette in and out |
| T | A transition out and back in: a TV off and a spin, in turn |
| P | Pause; P or Escape resumes |
| Left / Right | Change the boat's speed and direction |
| Escape | Back to the cards |

---

## Summary

- One compositor can draw every effect of parts 6 to 11 in one scene: layers in pieces, at their own speeds, flipped, faded and shifted.
- A picture drawn in pieces moves as one when every piece is moved by the same transform about the same point of the screen. A `layer_style`'s pivot is measured from its destination's corner, so each piece needs its own pivot to name that point.
- Tints multiply: a flash over a reflection is the reflection's tint times the flash's.
- Order the layers as a pipeline: the scene, then light (`add`), then a colour grade (`mod`), then a vignette (`mul`), then the HUD outside the camera.
- A style given to `draw_layer()` replaces the layer's own, blend included; the layer's own blend, `style_of(id).blend`, still picks the clear colour.
- Move the state in `fixed_update()` and let `render()` and the compositor show it. What `render()` must record, as the trails' last fade, takes its time from the simulation's clock, so the scene still pauses whole.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to **[Part 13: Lines, Curves and Fills](./13-lines-curves-and-fills.md)**.
