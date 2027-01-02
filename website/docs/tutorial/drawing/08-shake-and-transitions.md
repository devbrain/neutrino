---
sidebar_position: 8
title: "Part 8: Shake and Transitions"
description: A hit that shakes the picture and flashes it red, an old TV switching off and a spin about the boat — all made by changing the layers' styles in fixed_update (offset, tint, scale, rotation and pivot), with nothing drawn differently.
---

# Part 8: Shake and Transitions

[Part 7](./07-blend-modes.md) faded layers by changing their opacity. A layer's style can also move it, scale it, turn it and tint it. In this part the night lake is shaken, switched off like an old TV, and spun away about the boat, and not one draw call changes for any of it:

| Effect | What it does | Style fields |
|---|---|---|
| A hit (key 1) | The picture jumps about, less and less, and flashes red | `offset`, `tint` |
| TV off (key 2) | The picture collapses to a thin line, then to a dot, and comes back | `scale` per axis |
| A spin (key 3) | The picture shrinks and turns a turn and a half into the boat's sail, and comes back | `scale`, `rotation_degrees`, `pivot` |

The key bar stays still through all of them.

The full source is `tutorials/drawing/08_shake_and_transitions.cc`. The style's fields are described under [The style](../../concepts/drawing/layers.md#the-style) on the Layers concept page. The transitions here move the layers of one scene; changing from one scene to another through a transition is a different thing, done by the scene stack ([Through a transition](../../concepts/scenes.md#through-a-transition), and [part 16](./16-layer-effects-and-transitions.md)).

---

## The theory

### Moving a picture as a whole

A layer is combined as one textured rectangle, a quad, and a quad can be placed with a 2-D transform: moved, scaled, turned. A point p of the layer, with a pivot c, a scale (sx, sy), an angle r and an offset o, lands at

```text
p' = c + R(r) × S(sx, sy) × (p − c) + o
```

The pivot is the point that stays where it is. Scaled about the centre, the picture shrinks towards the centre; turned about the boat, the world goes round the boat. None of it touches the layer's pixels, so it costs the same whatever the layer holds.

### Shake and flash

**Screen shake.** Each step the picture is moved by a random offset, within a reach that shrinks to 0 over the hit's 0.45 s: violent at first, then settling. Smoother shakes use noise instead of independent random jumps, and some scale the reach with the square of a "trauma" value that hits add to; the idea is the same.

**Flash.** A tint multiplies the colour channel by channel. White (255, 255, 255) changes nothing; (255, 70, 70) keeps red and cuts green and blue to about a quarter, so the picture turns red. The tint goes from red back to white over the first 0.18 s of the hit.

### Easing

A transition runs a progress p from 0 to 1, holds it, and runs it back. p follows smoothstep of the time, p = 3t² − 2t³, so it starts and ends gently. `night_lake::smooth()` computes it.

**TV off.** An old CRT switching off: the picture collapses to a thin line, then the line to a dot. Only the scale changes; the line keeps the picture's own colours, squeezed, and is not brightened. Over the first 60% of p the vertical scale goes from 1 to 0.006 (a line about two units high stays), over the last 40% the horizontal scale from 1 to 0, both about the centre of the screen:

```text
       p = 0               p = 0.6             p = 1
  +--------------+
  |              |
  |   picture    |     ==============            .
  |              |
  +--------------+
```

**Spin.** The scale goes from 1 to 0 and the angle from 0 to 540 degrees, a turn and a half, about the boat's sail: the picture whirls away into the boat, and back out.

---

## The mechanics

### Step 1: Three layers

```cpp
shake_scene()
    : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
      m_world(declare_layer({.size = neutrino::dim{world_w, world_h}})),
      m_keys(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
}
```

`render()` draws the scenery and the key bar once and the boat every frame, all unmoved, as in [part 6](./06-layers.md):

```cpp
void render() override {
    if (neutrino::needs_redraw(m_scenery)) {
        WITH_LAYER(m_scenery) {
            draw_scenery();
        }
    }
    if (neutrino::needs_redraw(m_keys)) {
        WITH_LAYER(m_keys) {
            draw_key_bar(m_font, "1 HIT   2 TV OFF   3 SPIN   ESC BACK");
        }
    }
    WITH_LAYER(m_world) {
        draw_boat(world_w / 2, waterline + bob(m_time), 1);
    }
}
```

Everything else happens in `fixed_update()`, which draws nothing. It moves the hit and the transition on, works out this step's offset, tint, scale, angle and pivot, and writes them into the styles.

### Step 2: The hit

Key 1 starts a hit; `m_hit` counts down the seconds left of it. The reach of the jumps and the redness both follow it down:

```cpp
// The hit: the picture jumps about, less and less, and is red at first.
const float reach = 7.0f * m_hit / hit_time;
std::uniform_real_distribution <float> jump(-reach, reach);
const neutrino::render_delta offset{jump(m_rng), jump(m_rng)};
const float red = smooth((m_hit - (hit_time - flash_time)) / flash_time);
const color tint = neutrino::colors::white.mix(hit_red, red);
```

The offset is a `render_delta`, two floats, so each jump keeps its fraction: the picture moves by fractions of a render unit too. It is chosen in `fixed_update()`, which runs at a fixed rate, so the shake is the same however fast the screen refreshes. `m_rng` is a `std::mt19937` with a fixed seed, 42, so a run shakes the same way every time.

### Step 3: The transition

Keys 2 and 3 start a transition when none is running. `transition_progress()` turns the seconds into p: out over 0.7 s, held for 0.25 s, back over 0.7 s.

```cpp
// The transition: out, a pause, back in.
const float p = transition_progress();
neutrino::layer_scale scale{};
float rotation = 0.0f;
std::optional <neutrino::render_delta> pivot;     // unset: the centre of the screen
if (m_spin) {
    scale = neutrino::layer_scale{1.0f - p};
    rotation = 540.0f * p;
    pivot = neutrino::render_delta{screen_w / 2, 2 * (waterline - 12)}; // the boat's sail
} else {
    // A line first, the height going to almost nothing; then a dot.
    const float collapse = std::min(p / 0.6f, 1.0f);
    const float shrink = std::clamp((p - 0.6f) / 0.4f, 0.0f, 1.0f);
    scale = neutrino::layer_scale{1.0f - shrink, 1.0f - 0.994f * collapse};
}
```

`layer_scale` holds a scale per axis: `layer_scale{sx, sy}`, or one float for both. A scale is finite and not negative, and 0 hides the layer; mirroring is done by the style's `flip`, not by −1. The spin's pivot is a `render_delta`, a distance in render units from the top-left of the rectangle the layer is drawn onto: the sail is 12 world pixels above the waterline, and a world pixel is two render units.

### Step 4: The same move for both layers

```cpp
// The same move for the scenery and the world. A pivot is measured from the
// rectangle the layer is drawn onto: here the whole screen for both, the
// world's 320x180 pixels being stretched over it.
for (const neutrino::layer_id id : {m_scenery, m_world}) {
    neutrino::layer_style& style = style_of(id);
    style.offset = offset;
    style.tint = tint;
    style.scale = scale;
    style.rotation_degrees = rotation;
    style.pivot = pivot;
}
```

`style_of(id)` returns the layer's style by reference; the default compositor reads it after `render()`. The key bar is not in the loop, so its style never changes: a HUD that must stay readable during a hit goes on a layer of its own for this reason.

---

## The engine side

How the compositor places a layer from its style:

- **The fields**: `offset` moves the layer, in render units, fractions too, after scaling and turning. `tint` multiplies its colour. `scale` is per axis. `rotation_degrees` turns it clockwise about the pivot. `pivot` is the point scale and rotation are about, in render units, fractions too, from the top-left of the rectangle the layer is drawn onto; unset, that rectangle's centre. Both are `render_delta`s and must be finite.
- **The rectangle the layer is drawn onto** is the whole screen here: a layer that mirrors the picture lands on its own pixels, and a layer with a size of its own is stretched over the render area. The engine scales that rectangle about the pivot, moves it by the offset, and draws it with the angle and the pivot, and with the flip, which mirrors the picture inside its rectangle.
- **Several layers move as one** when they get the same style and are drawn onto the same rectangle: the same pivot is then the same point for both. That the world has 320 × 180 pixels of its own makes no difference. A compositor that draws pieces of layers onto different rectangles must give each piece its own pivot; part 12 shows how.
- **What is left uncovered** where the shrunken or turned layers no longer cover the screen is not drawn: the scene's picture is transparent there, and the window shows black.

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 8
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 8` opens this part at once, and Escape goes back to the launcher's cards.

| Key | Action |
|---|---|
| 1 | A hit: shake and flash red |
| 2 | TV off, then on again |
| 3 | Spin away into the boat, then back |
| Escape | Back to the cards |

Things to try in the source:

- Spin about `{0, 0}`: the picture turns about the screen's top-left corner.
- Add `m_keys` to the loop that sets the styles: the key bar shakes and spins too.
- Collapse the TV to a vertical scale of 0 instead of 0.006: the line never shows.

---

## Summary

- A layer's style places it as one quad: `offset`, `scale` (per axis, `layer_scale`), `rotation_degrees` about `pivot`, `flip`, and `tint` for its colour.
- Changing the style in `fixed_update()` shakes, flashes, collapses or spins a layer without drawing it differently.
- Layers drawn onto the same rectangle with the same style move as one; a layer whose style is left alone, such as a HUD, stays still.
- The pivot is measured in render units from the top-left of the rectangle the layer is drawn onto.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to **[Part 9: Scrolling Layers](./09-scrolling-layers.md)**.
