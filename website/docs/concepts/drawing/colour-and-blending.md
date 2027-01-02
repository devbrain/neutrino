---
title: Colour and blending
description: Colours in neutrino — color, fcolor and the X11 palette, colour arithmetic, packing pixels, where palettes of indexed pixels live — and how drawn pixels combine with what is there — the five blend modes, tint and opacity, straight and premultiplied alpha, and the blend modes of layers.
---

# Colour and blending

Every draw call takes a colour, or reads the draw colour, and combines what it draws with what the target already holds by a **blend mode**. This page covers both.

---

## Colours

| Name | Channels | Use it for |
|---|---|---|
| `neutrino::color` | `std::uint8_t r, g, b, a`, 0–255 | everything the draw calls take. Default-constructed it is opaque black |
| `neutrino::fcolor` | `float r, g, b, a`, 0–1 | colour maths that wants continuous values: easing, gamma, mixing |
| `neutrino::colors::*` | named `color` constants | `colors::white`, `colors::forest_green`, `colors::transparent`... `colors::f::*` holds a few `fcolor` ones |

```cpp
#include <neutrino/video/color.hh>

const neutrino::color hp_bar{220, 40, 40};            // alpha defaults to 255: opaque
const neutrino::color glass{180, 220, 255, 96};       // translucent
const neutrino::color sky = neutrino::colors::sky_blue;
```

:::caution[The palette uses X11 values, not CSS]
The names follow the X11 colour list, and so do the values. A few common names differ from CSS: `colors::gray` is (190, 190, 190), where CSS gray is (128, 128, 128); `colors::green` is (0, 255, 0), which CSS calls lime. When the exact value matters, write it out: `neutrino::color{128, 128, 128}`.
:::

### Colour arithmetic

All of these are `constexpr`:

| Operation | Result |
|---|---|
| `a.mix(b, t)`, `neutrino::lerp(a, b, t)` | a linear blend, `t` from 0 to 1, alpha included. 8-bit results truncate: black mixed half with white is 127 |
| `c.premultiply()` | rgb × alpha, alpha kept: what straight `c` looks like over black |
| `c.luminance()` | perceived brightness: 0.2126 R + 0.7152 G + 0.0722 B |
| `c.to_grayscale()` | the luminance in r, g and b; alpha kept |
| `a + b` | channel-wise sum, saturating at 255; alpha too. `red + green` is yellow |
| `c * f`, `c.adjust_brightness(f)` | rgb × `f`, clamped; alpha kept. `c * 0.5f` darkens, `c * 1.5f` brightens |
| `neutrino::alpha_blend(src, dst)` | `src` over `dst` on the CPU, as the GPU blends |

```cpp
using namespace neutrino;

const color fade   = lerp(colors::black, colors::orange, intro_t);   // fade in from black
const color hover  = button_color * 1.2f;                            // a highlight
const bool  light  = background.luminance() > 128;                   // dark or light text on it?
```

**`fcolor` for maths.** Conversion is explicit both ways, so a float colour never slips into the 8-bit API: `fcolor{c}` maps 0–255 to 0–1, `color{f}` clamps to 0–1 and truncates (0.5 becomes 127). A round trip from `color` is exact. Do the maths in `fcolor` and convert once, at the draw.

**Packing pixels.** `to_rgba32(c)` packs a colour as `0xRRGGBBAA`, the layout of a streaming texture's default format and of an `rgba_canvas`'s locked rows; `from_rgba32()` unpacks it.

[Drawing tutorial, part 5](../../tutorial/drawing/05-colors.md) draws every operation in a colour lab.

### Palettes

The painter draws in colours. Pixels that are entries of a **palette**, a table of up to 256 colours, belong to an `indexed_canvas`, to [Simplex](../simplex.md#the-screen)'s 256-colour screen and to indexed images. On an indexed canvas or Simplex's 256-colour screen, a palette change recolours everything drawn in its entries with no redraw, which is how colour cycling and palette fades work. The `palette` type and the classic palettes (`ega_palette()`, `cga_palette(set)`, `vga_palette()`), `from_vga6()` and `load_palette()` are in `<neutrino/video/image/palette.hh>`; `palette_builder`, which builds one entry by entry and in ramps, is in `<neutrino/video/image/palette_builder.hh>`. [The canvas and palettes](./canvas.md#palettes) shows them at work.

---

## Blend modes

The **blend mode** says how a draw's pixels combine with the target's. It is [painter state](./painter.md#the-painter-state), set with `set_draw_blend_mode()`, and it applies to every draw that follows — shapes, pictures, sprites, text, textures and meshes alike. A texture keeps no blend of its own.

| `blend_mode` | Result | Use |
|---|---|---|
| `none` | the source replaces the target, alpha included | copying a picture as it is; clearing a part of a layer |
| `blend` (default) | source × alpha + target × (1 − alpha) | everything normal: translucency, soft edges |
| `add` | source × alpha added to the target | light, glow, fire, sparks, lasers |
| `mul` | source × target + target × (1 − alpha) | shadow, darkness, tinting what is below |
| `mod` | source × target; the source's alpha ignored | colouring everything under it |

```cpp
WITH_STATE() {
    neutrino::set_draw_blend_mode(neutrino::blend_mode::add);
    for (const spark& s : m_sparks) {
        neutrino::draw_circle_fill(s.at, s.radius, s.colour);      // overlapping sparks get brighter
    }
}
```

- **`add` only brightens.** Black adds nothing, so a glow picture on black needs no transparency. Overlaps saturate to white.
- **`mul` darkens, with opaque colour.** Opaque white leaves the target as it was, opaque black blackens it. A translucent colour adds part of the target back on top of the product, so it can brighten: translucent white, or a picture's transparent white pixels, make the target brighter. For soft shadows, draw opaque colour into a `mul` [layer](#blend-modes-of-layers) and fade the layer: a layer's colour is premultiplied, so there `mul` only darkens.
- **`mod` ignores alpha.** A transparent pixel multiplies the target by its colour, black by default: draw `mod` only where you want an effect.
- **`blend` is the default** for every scene, so translucent colours just work.

### Tint and opacity

Most draws that show a picture take a **tint** for the one call — `quad_params::tint`, `texture_draw_params::tint`, `text_params::color`, `mesh_params::tint` — and a layer has a tint and an **opacity** in its style:

- **A tint multiplies** colour and alpha. White leaves a picture as it is; `color{255, 0, 0}` keeps only its red; `color{255, 255, 255, 128}` makes it half transparent. A tint cannot make anything brighter.
- **A layer's opacity fades colour as well as alpha**, so an additive layer fades too, and a `mul` layer fades toward no change.
- **For a flash toward white**, add light: draw a white rectangle with `add` and a decaying alpha, or put the flash on a layer combined with `add`.

---

## Straight and premultiplied alpha

A pixel's colour can be stored two ways:

- **Straight**: the colour as given, and alpha says how much of it covers. `(255, 0, 0, 128)` is red at half cover. Images, atlases, fixed and streaming textures, and every colour you pass, are straight.
- **Premultiplied**: the colour already multiplied by alpha. Red at half cover is `(128, 0, 0, 128)`.

Blended drawing into a transparent target leaves premultiplied colour in it: red at alpha 128 drawn onto transparent black gives `(128, 0, 0, 128)`. So every target texture, layer and scene picture holds premultiplied colour, and must be combined with the premultiplied form of its blend, or its soft edges come out dark.

Neutrino does this for you. Every texture knows what its pixels hold (`alpha_mode()`): a target is premultiplied, the others straight. A draw picks the right form of the painter's blend from the texture it draws:

| Painter's blend | Straight source | Premultiplied source |
|---|---|---|
| `none` | none | none |
| `blend` | blend | premultiplied blend |
| `add` | add | premultiplied add |
| `mul` | mul | mul |
| `mod` | mod | mod |

- **Draw into layers and targets with `blend`** (or `add`). Drawn with `none`, a translucent colour is stored unmultiplied, and comes out too bright when combined. If you really draw a target with `none`, say so: `tex.set_alpha_mode(alpha_mode::straight)`.
- **An image exported premultiplied**, or a streaming texture you fill premultiplied, says so too: `set_alpha_mode(alpha_mode::premultiplied)`.
- **`to_image()` returns straight colour**: a premultiplied texture's pixels are divided by their alpha. A pixel with alpha 0 reads back as transparent black, even if additive light gave it colour.

---

## Blend modes of layers

A layer is combined with the layers below it by the blend in its [style](./layers.md#the-style), not the painter's:

| Layer `blend` | Cleared to | Use |
|---|---|---|
| `none` | transparent | a layer that covers everything: the cheapest. Pixels it does not cover come out black |
| `blend` (default) | transparent | almost every layer |
| `add` | transparent | a light layer, trails, glow |
| `mul` | transparent | a darkness or shadow layer: where it is transparent, what is below shows as it was |
| `mod` | opaque white | a colour over everything below: a sunset, night. Below full opacity it is drawn with `mul`, so it fades |

- **A layer is isolated.** Draws inside it blend with that layer's own pixels only; the layer as a whole then blends with what is below.
- **A scene's layers combine onto that scene's picture**, never onto the scenes below. An overlay that wants to darken the game draws a translucent rectangle.

```cpp
// Night: a mod layer, cleared to white, drawn into with the colour of the light
neutrino::layer_id m_night = declare_layer({.style = {.blend = neutrino::blend_mode::mod}});

void render() override {
    WITH_LAYER(m_night) {
        neutrino::draw_rect_fill(neutrino::rect{0, 0, 640, 360}, neutrino::color{90, 100, 160});   // blue dusk
        neutrino::draw_circle_fill(m_lamp, 60.0f, neutrino::colors::white);                        // a lamp's pool: no change
    }
}
```

[Drawing tutorial, part 7](../../tutorial/drawing/07-blend-modes.md) adds fireflies with `add`, a `mod` sunset and a `mul` vignette.

---

## Next

- [The camera](./camera.md): drawing a world larger than the screen.
- [Layers](./layers.md): blend modes, opacity and tint, per layer.
