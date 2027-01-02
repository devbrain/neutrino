---
title: The compositor
description: How a scene's layers become its picture — the default compositor, writing your own, the composition it receives (layers, draw_layer with a style, textures, the scenes below), drawing over the result, and patterns from reordering to reflections, parallax wrapping and picture-in-picture.
---

# The compositor

A scene with layers draws into them during `render()`. Right after `render()` returns, the scene's **compositor** draws the finished layers onto the scene's picture. Every scene starts with the default one, which is all most scenes need:

```cpp
void default_compositor(neutrino::composition& c) {
    for (const neutrino::layer_id id : c.layers()) {   // the base layer, then the declared ones
        if (c.has_content(id)) {                       // pushed this frame, or kept on demand
            c.draw_layer(id);                          // with its own style
        }
    }
}
```

The default covers every layer that a [style](./layers.md#the-style) can describe: faded, tinted, moved, scaled, turned, cut to a part, stretched elsewhere, blended, bent by effects. Replace it when a scene needs something a style cannot say:

- layers in another order than declared, or one left out;
- a layer drawn twice: a reflection, a shadow, a second view;
- a layer drawn in pieces: wrapped scrolling, strips that waver;
- something drawn over or between the layers: a vignette, a debug overlay;
- the pictures of the scenes below, drawn small on a card.

The header is `<neutrino/video/painter/composition.hh>`.

---

## Setting a compositor

`set_compositor` (a `base_scene` member) replaces the scene's compositor; `get_compositor()` returns it:

```cpp
level_scene() {
    set_compositor([this](neutrino::composition& c) {
        c.draw_layers(c.layers().front(), m_world);       // the base layer up to the world
        c.draw_layer(m_world, {.opacity = 0.3f,           // the band above the shore again,
                               .flip = neutrino::flip_mode::vertical,      // mirrored and faded:
                               .source = neutrino::rect{0, m_shore_y - m_lake_h, 640, m_lake_h},
                               .destination = neutrino::to_render_rect(neutrino::rect{0, m_shore_y, 640, m_lake_h})});
        c.draw_layer(m_hud);
    });
}
```

- A compositor is any callable taking a `neutrino::composition&`: a lambda capturing `this`, a member function bound to it, a free function.
- Set it in the constructor, or later; `set_compositor(neutrino::default_compositor)` puts the default back.
- An empty compositor is refused, and so is a `set_compositor` from inside the running compositor.
- A scene that declares no layer has no compositor to run: it draws straight onto its picture.

---

## The composition

The `composition` a compositor receives is valid only during that call: keep nothing of it.

| Call | Gives or does |
|---|---|
| `layers()` | the base layer, then the declared layers, in declaration order |
| `has_content(id)` | true if the layer has something to show: pushed this frame, or on demand and not needing a redraw |
| `draw_layer(id)` | draws the layer onto the picture with its own style; nothing for a layer without content |
| `draw_layer(id, style)` | draws it with `style` instead of its own: a second copy, a part, another blend, effects |
| `draw_layers(first, last)` | `draw_layer(id)` for each layer from `first` to `last`, both included, in declaration order |
| `texture(id)` | the layer's texture, for `draw_texture` or `draw_mesh`; null while it has none |
| `below()` | the pictures of the visible scenes below this one, bottom to top, without those with nothing drawn |

- **A layer the compositor does not draw is not shown.** A debug layer is drawn only when debugging; a layer can be hidden without touching its drawing code.
- **A style given to `draw_layer` replaces the layer's own whole.** `c.draw_layer(m_world, {.opacity = 0.5f})` draws the world at half opacity with the default for everything else — no offset, no tint — whatever `style_of(m_world)` holds. To change one field, start from a copy of the layer's own: `auto s = style_of(m_world); s.opacity = 0.5f; c.draw_layer(m_world, s);`.
- **Layers are drawn in the picture's own pixels**, with the screen's mapping and clip turned off, so a layer drawn in place lands exactly on the pixels it came from, and the painter's clip does not apply to it.
- **Each call into it checks the layer**: a layer of another scene is refused, and a `draw_layers` range must run forward.

### Drawing over and between the layers

While the compositor runs, the painter's draw calls draw onto the scene's picture, in render units, with the default painter state whatever `render()` left. So a compositor can draw between layers and over them:

```cpp
set_compositor([this](neutrino::composition& c) {
    c.draw_layers(c.layers().front(), m_world);
    draw_vignette();                                 // over the world, under the HUD
    c.draw_layer(m_hud);
    if (m_show_bounds) {
        draw_layer_bounds();                         // a debug overlay over everything
    }
});
```

Pushing a layer inside a compositor fails: the layers are finished.

### Wrapping a compositor

A compositor can wrap the current one without knowing how the scene composes its frame, so a feature added later — a debug overlay, a vignette — works with any scene:

```cpp
const neutrino::compositor scene = get_compositor();
set_compositor([scene, this](neutrino::composition& c) {
    scene(c);                // the frame, composed as the scene composes it
    draw_debug_overlay();    // then something over all of it
});
```

---

## Patterns

### Reordering and hiding

```cpp
set_compositor([this](neutrino::composition& c) {
    c.draw_layer(c.layers().front());               // the base layer
    if (m_overlays.fog)   { c.draw_layer(m_fog); }
    if (m_overlays.units) { c.draw_layer(m_units); }  // units over the fog, though declared under it
    c.draw_layer(m_hud);
});
```

### Scrolling a layer for ever

A layer drawn once and scrolled by copying it in two parts, the part that went off one side drawn in at the other. Each part is one quad; redrawing the scenery would take thousands of draws. From [Drawing tutorial, part 9](../../tutorial/drawing/09-scrolling-layers.md):

```cpp
// s: how far the layer has scrolled, 0 to W - 1, in render units; H: its height
void draw_scrolled(neutrino::composition& c, neutrino::layer_id id, int s) {
    c.draw_layer(id, {.source = neutrino::rect{s, 0, W - s, H},
                      .destination = neutrino::to_render_rect(neutrino::rect{0, 0, W - s, H})});
    if (s > 0) {
        c.draw_layer(id, {.source = neutrino::rect{0, 0, s, H},
                          .destination = neutrino::to_render_rect(neutrino::rect{W - s, 0, s, H})});
    }
}
```

A part given the same size as source and destination is copied without stretching. The `source` is a `rect`, in whole units; the `destination` is a `render_rect` of floats, which `to_render_rect` makes from the same whole units.

### A layer drawn in strips

A reflection that ripples, or land that wavers in a heat haze, is one layer drawn again in thin horizontal strips, each moved a little sideways by a sine of its row and the time. [Drawing tutorial, part 10](../../tutorial/drawing/10-reflection-and-haze.md) draws both. For a smooth bend rather than steps, put a `wave_horizontal` in the strip's style, or the layer's: see [Meshes and effects](./meshes-and-effects.md).

### Picture-in-picture

`texture(id)` is the layer's texture, to draw with any draw call:

```cpp
set_compositor([this](neutrino::composition& c) {
    neutrino::default_compositor(c);
    if (const neutrino::texture* world = c.texture(m_world)) {
        neutrino::draw_texture(*world, neutrino::rect{480, 16, 144, 81});   // a small copy, top right
        neutrino::draw_rect(neutrino::rect{480, 16, 144, 81}, neutrino::colors::white);
    }
});
```

The texture is the layer's own pixels: for a layer at the scene's resolution, the window's pixel size; for one with a size of its own, that size.

### The scenes below

`below()` is the pictures of the visible scenes below this one, bottom to top. A pause scene can draw the frozen game on a card, as [Drawing tutorial, part 11](../../tutorial/drawing/11-pause-overlay.md) does:

```cpp
set_compositor([this](neutrino::composition& c) {
    c.draw_layer(m_veil);                                   // a translucent dimmer
    if (!c.below().empty() && c.below().back() != nullptr) {
        neutrino::draw_texture(*c.below().back(), m_card);  // the game, small, on a card
    }
    c.draw_layer(m_menu);
});
```

A compositor reaches other scenes only through their finished pictures, never their layers. The pictures are read-only, and valid during the call.

### One effect over several layers together

A style's effects bend one layer. To bend several layers as one picture — the scenery and the world, but not the HUD — give each the same effect, by reference, in its style. Every layer's grid is laid where its flat settings put it and moved by the same effect, so the layers bend as one, and the compositor needs no change:

```cpp
void on_enter() override {
    style_of(m_scenery).effects = {std::ref(m_ripple)};   // one effect, the scene's member,
    style_of(m_world).effects = {std::ref(m_ripple)};     // in both styles: they bend alike
}
```

[Drawing tutorial, part 16](../../tutorial/drawing/16-layer-effects-and-transitions.md) wobbles a night lake's scenery and boat this way, under a HUD that stays still.

---

## When it runs

1. The scene's `render()` returns, with every push popped.
2. The compositor runs, onto the scene's picture, with the default painter state.
3. The layers pushed this frame are marked drawn, so an on-demand layer stops needing a redraw.
4. The scene above renders next; by then this scene's picture is finished, so its `below()` is ready.

A compositor that throws is treated like a `render()` that throws: the application ends, naming the cause.

---

## Next

- [Scenes, pictures and transitions](./scene-pictures-and-transitions.md): what happens to the scene's picture next.
- [Drawing tutorial, part 12](../../tutorial/drawing/12-night-lake.md): one compositor for eight layers.
