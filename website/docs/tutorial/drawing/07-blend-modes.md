---
sidebar_position: 7
title: "Part 7: Blend Modes and Trails"
description: Fireflies with glowing trails added to the night, a sunset that colours everything below it and a vignette that darkens the edges — three layers, each combined with its own blend mode, faded in and out through style_of.
---

# Part 7: Blend Modes and Trails

In [part 6](./06-layers.md) every layer was laid over the ones below it. A layer can also be combined in other ways: added to what is below, like light, or multiplied with it, like a coloured filter. In this part the night lake gets three such layers:

| Layer | Blend | What it does |
|---|---|---|
| The fireflies | `add` | Their light adds to the night; old positions fade into trails |
| A sunset, orange to rose | `mod` | Colours everything below it; key 2 fades it in and out |
| A vignette, white in the middle | `mul` | Darkens the edges; key 3 fades it in and out |

The full source is `tutorials/drawing/07_blend_modes.cc`. The blend modes of layers are listed under [Blend modes of layers](../../concepts/drawing/colour-and-blending.md#blend-modes-of-layers) on the Colour and blending concept page.

---

## The theory

### Blend modes

When a layer is combined, each of its pixels, the source S, meets the pixel already there, the destination D. A blend mode is the formula for the new D. With colour channels as numbers from 0 to 1, and S.a the source's alpha:

| Mode | New D | Use |
|---|---|---|
| `blend` (normal) | S + D × (1 − S.a) | a translucent picture over another |
| `add` | S + D | light: glows, fire, sparks |
| `mul` | S × D + D × (1 − S.a) | darkness, shadows |
| `mod` | S × D | a colour over everything below |
| `none` | S | an opaque copy, the cheapest |

These are the forms for **premultiplied** colour, where a pixel's colour is already multiplied by its alpha: half-transparent white is stored as (0.5, 0.5, 0.5, 0.5). A layer holds premultiplied colour, because it starts transparent and drawing into it with some alpha leaves colour times alpha. The textbook straight-alpha formula, D = S × S.a + D × (1 − S.a), would multiply by alpha a second time and darken every translucent edge. The engine uses the premultiplied form for every layer, so there is no form to choose.

**Add** can only brighten, and black adds nothing. Light behaves so: two lamps on a wall light it with the sum of their light. A firefly adds its light to the sky behind it, and a layer that is black wherever there is no firefly leaves the picture alone there. Inside the layer the fireflies are drawn with normal blending, so one that crosses another covers it; only the layer as a whole is added.

**Multiply**, `mul` and `mod`, can only darken, and white leaves the picture as it is. This is a coloured filter, a gel on a lamp. An orange-to-pink gradient multiplied with the night keeps every shape and warms every colour; a picture that is white in the middle and dusky at the edges darkens only the edges. The two differ in alpha. `mul` takes it into account: a transparent pixel (S = 0, S.a = 0) gives D, no change. `mod` ignores it: a transparent pixel gives black.

### Trails

A trail is what an old CRT screen or a long camera exposure shows: what moves leaves a fading image behind. It is made with feedback. Instead of clearing the picture each frame, darken what is there by a fraction a and draw the new frame over it. What was drawn n fades ago keeps (1 − a)ⁿ of its brightness. Here a fade takes away a = 66/255, about 26%, every 0.06 s: a trail falls to a third in about 0.2 s and below a tenth in half a second.

The catch is 8-bit colour. A channel holds whole numbers from 0 to 255, and the GPU rounds each result. Darkening a value v by a fraction a gives v × (1 − a), and when v × a is less than one half that rounds back to v: the value never moves again. A fade of 2% each frame leaves every value below 25 stuck for ever, a dull haze wherever a firefly has been. A fade of 26% leaves only the value 1 stuck, which cannot be seen. So the fade comes in big steps now and then, not in small ones every frame.

---

## The mechanics

### Step 1: Declare the layers with their blends

A layer's blend is part of its style. It is given at declaration as `layer_settings::style.blend`:

```cpp
blend_modes_scene()
    : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
      m_fireflies(declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                 .style = {.blend = neutrino::blend_mode::add}})),
      m_sunset(declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                              .style = {.blend = neutrino::blend_mode::mod, .opacity = 0.0f}})),
      m_vignette(declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                .style = {.blend = neutrino::blend_mode::mul}})),
      m_keys(declare_layer({.redraw = neutrino::redraw_mode::on_demand})) {
}
```

From the bottom up, in the order the `layer_id` members are declared in the class. As in [Part 6](./06-layers.md#step-1-declare-the-layers), it is that order that counts, not the order of the initialiser list:

| | Layer | Redraw | Blend | Holds |
|---|---|---|---|---|
| 5 | `m_keys` | on demand | `blend` | the key bar |
| 4 | `m_vignette` | on demand | `mul` | white middle, dusky edges |
| 3 | `m_sunset` | on demand | `mod` | warm orange to rose, starting at opacity 0 |
| 2 | `m_fireflies` | on demand | `add` | the fireflies and their trails |
| 1 | `m_scenery` | on demand | `blend` | sky, lake, mountains, hills |

`mul` and `mod` act on what is below them when they are combined. The sunset colours the fireflies, which are below it; the key bar, above it, keeps its colours.

### Step 2: The pictures that never change

The scenery, the sunset, the vignette and the key bar are drawn once:

```cpp
if (neutrino::needs_redraw(m_sunset)) {
    WITH_LAYER(m_sunset) {
        draw_sunset();
    }
}
if (neutrino::needs_redraw(m_vignette)) {
    WITH_LAYER(m_vignette) {
        draw_vignette();
    }
}
```

A layer is cleared to transparent, except a `mod` layer. `mod` ignores alpha, so a transparent pixel, black, would turn what is below it black; a `mod` layer is cleared to opaque white, which changes nothing.

### Step 3: The fireflies and their trails

The fireflies are the only thing drawn every frame. Their layer is still an on-demand layer, because with trails on it must keep what it had:

```cpp
WITH_LAYER(m_fireflies) {
    if (!m_trails || neutrino::needs_redraw(m_fireflies)) {
        // No trails, or nothing kept: start from a transparent layer.
        neutrino::clear();
        m_faded_at = m_time;
    } else if (m_time - m_faded_at >= fade_every) {
        // The fade: a big step now and then, not a small one every frame,
        // which 8-bit rounding would stop short of black. The black also makes
        // the layer opaque, which add ignores.
        neutrino::draw_rect_fill(screen, color{0, 0, 0, fade_alpha});
        m_faded_at = m_time;
    }
    draw_fireflies(m_flies, m_time);
}
```

with

```cpp
static constexpr float fade_every = 0.06f;        // seconds
static constexpr std::uint8_t fade_alpha = 66;    // takes away about a quarter
```

The fade is black drawn with normal blending into the layer, which also raises the layer's alpha: the faded parts become black and opaque. That works only because the layer is added. `add` ignores the layer's alpha and adds its colour, and black adds nothing. A trails layer combined with normal blending would cover the scene with a black sheet.

### Step 4: Fading the filters in and out

Keys 2 and 3 switch the sunset and the vignette on and off. `fixed_update()` moves each layer's opacity towards 0 or 1, by 1.2 a second, so a fade takes a little under a second:

```cpp
// Moves @p value towards @p target by at most @p step.
void approach(float& value, float target, float step) {
    value += std::clamp(target - value, -step, step);
}
// ...
// A fade takes a little under a second.
approach(style_of(m_sunset).opacity, m_sunset_on ? 1.0f : 0.0f, 1.2f * seconds);
approach(style_of(m_vignette).opacity, m_vignette_on ? 1.0f : 0.0f, 1.2f * seconds);
```

`style_of(id)` returns the layer's style by reference, and it is live: the compositor reads it after `render()`. Nothing is redrawn into the layer; only its opacity changes.

---

## The engine side

How a layer's style meets its blend:

- **Opacity scales colour as well as alpha**, so it fades every blend towards no change: `add` towards adding nothing, `mul` towards multiplying by 1.
- **`mod` cannot fade**, because it ignores alpha. Below full opacity the engine combines a `mod` layer with `mul` instead, which gives D × (1 − o + c × o) for an opaque pixel of colour c at opacity o: the colour faded by o.
- **`tint`** multiplies the layer's colour the same way; [part 8](./08-shake-and-transitions.md) flashes the picture red with it.
- **A layer at opacity 0 is still combined**, at the cost of one quad. A compositor of your own can skip it instead; part 12 does.
- **A layer is isolated.** Blend modes inside a layer see only that layer: a `mul` rectangle drawn into the vignette layer would multiply the vignette, not the scene. A layer's blend acts on the layers below it only when it is combined.

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 7
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 7` opens this part at once, and Escape goes back to the launcher's cards.

| Key | Action |
|---|---|
| 1 | Trails on or off |
| 2 | Fade the sunset in or out |
| 3 | Fade the vignette in or out |
| Escape | Back to the cards |

Things to try in the source:

- Fade a little every frame: `fade_every = 0.0f`, `fade_alpha = 5`. A haze stays wherever the fireflies have been.
- Declare `m_fireflies` with the default blend instead of `add`: within a second the fades turn the layer into black that hides the scene.
- Move the `m_keys` member up to between `m_fireflies` and `m_sunset` in the class (changing only the initialiser list does nothing). The key bar then lies below the sunset and the vignette. The vignette is on from the start, so the bar at once darkens towards its ends. The sunset starts at opacity 0 and switched off, so nothing more changes until key 2 fades it in; then the bar's light text takes the rose of the sunset's bottom rows.

---

## Summary

- A layer's blend is `style.blend`: `blend` (the default), `add`, `mul`, `mod` or `none`. Layers hold premultiplied colour, and the engine combines them with the premultiplied form of the blend.
- `add` brightens, for light; `mul` and `mod` darken, for filters. `mul` leaves transparent pixels alone; `mod` ignores alpha, and its layer is cleared to opaque white.
- `style_of(id).opacity` fades a layer without redrawing it.
- A trail is a layer that is not cleared but faded in big steps now and then, because 8-bit rounding stops small fades short of black.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to **[Part 8: Shake and Transitions](./08-shake-and-transitions.md)**.
