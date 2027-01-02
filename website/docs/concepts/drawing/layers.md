---
title: Layers
description: A scene's layers in full — why to use them, declaring and drawing into them, the base layer, every-frame and on-demand layers, a resolution of a layer's own, the live style (opacity, tint, offset, scale, rotation, source, destination, blend, effects), UIs on layers, device resets and cost.
---

# Layers

Every draw call draws when it is called, and a scene without layers draws straight onto its picture, which is cleared every frame. That is simple, and it is enough until a scene wants one of these:

- **An order that is not the code's.** The HUD on top even when it is drawn first.
- **A picture kept between frames.** Scenery that costs a lot to draw and never changes; a HUD that changes once a second.
- **Another resolution.** A pixel-art world at 320 × 180 under text drawn at 640 × 360.
- **One part moved, faded or bent as a whole.** A shake that leaves the HUD still, a menu that fades in, a board that turns over in 3-D.

A **layer** answers all four. It is a picture off the screen — a texture the engine owns — that the scene declares ahead of time and draws into while it is pushed. After `render()`, the scene's [compositor](./compositor.md) combines the layers, bottom to top, into the scene's picture, each with its **style**: how much it is faded, moved, scaled, turned or tinted.

```text
       layers (textures)                          the scene's picture

    3  [ HUD            ] ---.
    2  [ world, 320x180 ] ---+---> compositor ---> [ picture ] ---> window
    1  [ scenery        ] ---'
```

Drawing stays immediate: a layer is only *where* draws go. Nothing is recorded or replayed.

The headers are `<neutrino/video/painter/layer_ops.hh>` (pushing, popping, clearing), `layer_settings.hh`, `layer_style.hh` and `composition.hh`; `<neutrino/video/painter.hh>` includes them all. [Drawing tutorial parts 6–12](../../tutorial/drawing/06-layers.md) build a scene with eight layers one technique at a time.

---

## Declaring layers

A scene declares its layers in its constructor, normally in member initialisers. **Declaration order is the z-order**: the first declared is at the bottom, whatever order the layers are drawn in.

```cpp
#include <neutrino/video/painter.hh>

class level_scene final : public neutrino::base_scene {
    private:
        neutrino::layer_id m_scenery = declare_layer({.redraw = neutrino::redraw_mode::on_demand});
        neutrino::layer_id m_world   = declare_layer({.size = neutrino::dim{320, 180}});
        neutrino::layer_id m_hud     = declare_layer();
};
```

`declare_layer` takes a `layer_settings`, every field of which has a default:

| Field | Default | Means |
|---|---|---|
| `size` | unset: the scene's own resolution | the layer's own resolution ([below](#a-resolution-of-its-own)) |
| `redraw` | `redraw_mode::every_frame` | cleared every frame, or kept between frames ([below](#every-frame-or-on-demand)) |
| `style` | the identity: opaque, in place | how the layer is drawn when combined ([below](#the-style)) |

- **A `layer_id` is a small value.** Copy it freely; it names one layer of one scene. Every layer call checks it: an id of another scene, or a default-constructed `layer_id{}`, is refused.
- **Declaring takes no texture.** A layer takes its texture at its first push, and gives it back when the scene goes.
- **A scene that declares no layer pays nothing.** It draws straight onto its picture, and has no compositor to run.
- `declare_layer` and `style_of` are protected members of `base_scene`: the scene manages its own layers. The free functions below take a `layer_id`, so a helper given one can draw into it without holding the scene.

---

## Drawing into a layer

A layer receives draws while it is **pushed**. Push it for a block with `WITH_LAYER`:

```cpp
void render() override {
    WITH_LAYER(m_hud) {                 // drawn first, still on top: declared last
        draw_hud();
    }
    WITH_LAYER(m_world) {
        draw_world();
    }
}
```

| Call | Does |
|---|---|
| `WITH_LAYER(id) { ... }` | pushes the layer for the block; pops it when the block ends, also on `return`, `break` or an exception |
| `scoped_layer(id)` | pushes now; pops when the returned scope ends |
| `push_layer(id)`, `pop_layer()` | the same by hand |
| `clear()`, `clear(color)` | clears what draws land on now — the current layer, or a texture or canvas bound with `WITH_TARGET` — to its clear colour, or fills it with `color` |
| `needs_redraw(id)` | whether an on-demand layer must be drawn in full |

- **Pushing, popping and `needs_redraw` work only during the scene's `render()`.** Pushing a layer in `fixed_update()` or in the compositor fails: the compositor gets the finished layers. `clear()` works wherever the painter does, on the target bound then.
- **The first push of a layer in a frame clears it**, unless it is redrawn on demand. Pushing it again later in the same frame continues drawing on it.
- **Pushes nest.** A helper can push the HUD while the world is current; popping returns to the world. Nesting changes where draws go, never the z-order.
- **Every push is popped before `render()` returns.** A frame left with a layer pushed fails, naming the layer. `WITH_LAYER` and `scoped_layer` make this automatic.
- **Pushing a layer does not touch the painter state.** The colour, blend, clip and camera stay as they were: a layer is *where* draws go, the state *how*. A helper that pushes a layer and changes the colour wraps the change in `WITH_STATE`.
- **Inside a layer, coordinates are render units** for a layer at the scene's resolution, and the layer's own pixels for a layer with a size of its own.
- **Do not put a semicolon after `WITH_LAYER(id)`**: the layer would be popped before the block. GCC warns (`-Wempty-body`); Clang does not.

Each push of another target ends the renderer's current batch of draws. Push each layer once per frame, and draw everything it holds inside that push, rather than pushing it per object.

### The base layer

The first `declare_layer` also makes a **base layer**, under every declared layer. Drawing with no layer pushed goes there:

```cpp
void render() override {
    draw_backdrop();                    // the base layer
    WITH_LAYER(m_hud) {
        draw_hud();                     // the HUD layer
    }
    draw_more_backdrop();               // the base layer again
}
```

- It has the scene's resolution, is cleared every frame and is always combined.
- It has **no style**: it is drawn as it is, and `style_of` refuses it. Drawing that must move or fade goes on a declared layer.
- A [compositor](./compositor.md) of the scene's own reaches it as `composition::layers().front()`.

The base layer is why a scene can adopt layers one at a time: declaring a HUD layer leaves the rest of its drawing where it was.

---

## Every frame or on demand

`layer_settings::redraw` says what a layer holds in a frame that does not draw it:

| | `every_frame` (the default) | `on_demand` |
|---|---|---|
| At its first push in a frame | cleared | keeps what it had; new draws add to it |
| In a frame that does not push it | shows nothing | shows its old contents |
| Emptied by | every frame | `clear()` only |
| Its texture | goes back to the engine's pool in a frame that does not push it | kept every frame |

An on-demand layer is drawn when its owner decides: scenery drawn once, a HUD drawn when the score changes, a trail that builds up over frames. It can still lose its picture — the window is resized, the presentation changes, or the GPU resets its render targets — and `needs_redraw(id)` says when:

```cpp
// m_score = declare_layer({.redraw = neutrino::redraw_mode::on_demand});

void render() override {
    if (m_score_changed || neutrino::needs_redraw(m_score)) {
        WITH_LAYER(m_score) {
            neutrino::clear();          // start again: an on-demand layer keeps its old picture
            draw_score();
        }
        m_score_changed = false;
    }
    WITH_LAYER(m_world) {
        draw_world();                   // every frame
    }
}
```

- **`needs_redraw(id)` is true** in the layer's first frame, after a resize if the layer follows the scene's size, and after a reset of the render targets or the device.
- **It gives one answer for the whole frame**, and turns false at the end of a frame that pushed the layer. Two helpers that each draw part of the layer both see `true`, and both redraw their part.
- **Redraw all of it when it is true.** The layer holds only its clear colour then; a partial update would leave the rest empty.
- **Until it is drawn again, it is not combined.** A layer that lost its picture shows nothing, never stale pixels.
- **For an every-frame layer it is always false**: such a layer keeps nothing, and is drawn every frame anyway.
- **`clear()`** empties the current layer to transparent — to opaque white for a `mod` layer. On an every-frame layer it is never needed.
- **`clear(color)`** fills the current layer with `color`, its alpha too: a plain fill, with no blending, tint or clip, so a `mod` layer holds `color` as well.

An on-demand layer that follows a moving camera is stale as soon as the camera moves, so redraw it when the camera moves too, or draw the moving part on an every-frame layer.

### Building up a picture

An on-demand layer that is never cleared accumulates: each frame's draws add to the last. That is how trails and paint work. To make old marks fade, draw a translucent black rectangle over the whole layer now and then, before the new marks:

```cpp
// m_trails: declared {.redraw = neutrino::redraw_mode::on_demand, .style = {.blend = neutrino::blend_mode::add}}
WITH_LAYER(m_trails) {
    if (neutrino::needs_redraw(m_trails)) {
        neutrino::clear();
    } else if (m_time - m_faded_at >= 0.06f) {                 // a big step now and then
        neutrino::draw_rect_fill(neutrino::rect{0, 0, 640, 360}, neutrino::color{0, 0, 0, 66});
        m_faded_at = m_time;
    }
    neutrino::draw_circle_fill(m_ball, 4.0f, neutrino::colors::cyan);   // the new mark
}
```

- **Combine the layer with `add`.** The black fade makes the faded parts opaque black; added, black adds nothing, so the scene below shows through. With the default `blend`, the trails layer would cover the scene with a black sheet.
- **Fade in big steps.** Colour channels are 8-bit: a fade of 2% a frame leaves every value below 25 stuck for ever, a dull haze. A fade of 26% every 0.06 s leaves only the value 1, which cannot be seen.

[Drawing tutorial, part 7](../../tutorial/drawing/07-blend-modes.md) draws firefly trails this way and explains the arithmetic.

---

## A resolution of its own

A layer without a `size` mirrors the scene's picture: it has the pixel size of the window (1280 × 720 for a 640 × 360 screen shown twice as large) and the same mapping of render units, so what is drawn into it lands where it would on the screen, as sharp as the window allows. It follows the window through resizes.

A layer **with a `size`** is drawn into in its own pixels, `(0, 0)` to `(size.width − 1, size.height − 1)`, and stretched over the render area when it is combined:

```cpp
neutrino::layer_id m_world = declare_layer({.size = neutrino::dim{320, 180}});   // under a 640 x 360 screen
```

- **Each layer pixel covers 2 × 2 render units** here, so pixel art drawn into it stays chunky next to text drawn at the full resolution, and it moves in whole layer pixels.
- **Layer textures are nearest-filtered**: a layer pixel becomes a crisp block on screen, not a blur.
- **It costs in its own pixels.** A 320 × 180 layer is a quarter of the fill of a 640 × 360 one, and a sixteenth of a 1280 × 720 window's.
- **It can land anywhere.** With a `destination` in its style it is stretched onto that rectangle instead of the render area. A pause pattern over a puzzle board can be one layer pixel per 4 × 4 cell, stretched over the board:

```cpp
// board: a neutrino::rect, in render units
m_plasma = declare_layer({.size = neutrino::dim{board.w / 4, board.h / 4},
                          .style = {.destination = neutrino::to_render_rect(board)}});
```

[Drawing tutorial, part 6](../../tutorial/drawing/06-layers.md) runs a boat at 320 × 180 under a HUD at full resolution.

---

## The style

`style_of(id)` is the layer's style: how it is drawn when the layers are combined. It starts as `layer_settings::style`, and it is **live**: change it at any time, in `fixed_update()` or in `render()`, and the compositor reads it after `render()`. Animating it frame by frame is how a layer fades, shakes, zooms or turns — and nothing is redrawn into the layer.

```cpp
void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot&) override {
    style_of(m_world).offset = m_shake.offset(dt);           // the world shakes; the HUD does not
    style_of(m_menu).opacity = m_fade_in.value(dt);           // the menu fades in
}
```

| Field | Type | Default | Does |
|---|---|---|---|
| `blend` | `blend_mode` | `blend` | how the layer combines with what is below ([below](#blend-modes)) |
| `opacity` | `float` | 1 | 0 (invisible) to 1; fades colour as well as alpha |
| `tint` | `color` | white | multiplies the layer's colour: fade to black, a red damage flash, night |
| `offset` | `render_delta` | `{0, 0}` | moves the layer, in render units, fractions too: screen shake |
| `scale` | `layer_scale` | 1 | scales about the pivot, per axis; a `float` scales both. 0 hides the layer |
| `rotation_degrees` | `float` | 0 | turns clockwise about the pivot |
| `pivot` | `optional<render_delta>` | the centre | the centre of scale and rotation, from the top-left of the rectangle the layer lands on |
| `flip` | `flip_mode` | none | mirrors horizontally, vertically or both (not diagonally) |
| `source` | `optional<rect>` | all of it | only this part of the layer |
| `destination` | `optional<render_rect>` | in place | where the layer, or its source part, lands: stretched onto this rectangle |
| `effects` | `vector<mesh_effect>` | none | mesh effects that bend the layer ([below](#effects)) |
| `grid` | `optional<grid_size>` | from the layer's size | the cells of the effects' grid |

**The order of the transforms.** The layer (or its `source` part) is put on its `destination`, or in place; then it is flipped, scaled and turned about the pivot, then moved by the offset; then the effects bend it. Positions and sizes are in render units, except `source` for a layer with a size of its own, which is in the layer's own pixels. `offset`, `pivot` and `destination` are floats, so a layer is placed, moved and animated by fractions of a unit; `source` is a `rect` of whole units.

Some styles, each a few lines in `fixed_update()`:

```cpp
// A menu fading in over half a second
m_t = std::min(1.0f, m_t + dt.count() / 0.5f);
style_of(m_menu).opacity = m_t;

// Fade to black: the tint runs from white to black
const auto v = static_cast <std::uint8_t>(255.0f * (1.0f - m_t));
style_of(m_world).tint = neutrino::color{v, v, v};

// An old TV switching off: the picture collapses to a line
style_of(m_world).scale = neutrino::layer_scale{1.0f, 1.0f - m_t};

// A spin about the boat rather than the middle
style_of(m_world).pivot = m_boat_at;                       // a neutrino::render_delta: render units from the screen's top-left
style_of(m_world).rotation_degrees = 360.0f * m_t;

// A dialog sliding down from above the screen
style_of(m_dialog).offset = neutrino::render_delta{0.0f, -200.0f * (1.0f - m_t)};
```

- **`opacity` fades colour as well as alpha**, so a layer of additive light fades too.
- **`tint` multiplies**: white leaves the layer as it is, and no tint makes it brighter. A flash toward white is a second layer drawn with `add`, or a white rectangle whose alpha decays.
- **`scale` and `rotation_degrees` must be finite**, and `scale` not negative; mirroring is `flip`. A diagonal flip is refused.
- **`source` must have area and lie inside the layer**, or the scene's frame fails when the layer is combined.
- **The scene's picture has no style.** A whole scene fades or shakes through its layers: `style_of(m_menu).opacity = t`, not a setting on the scene.

[Drawing tutorial, part 8](../../tutorial/drawing/08-shake-and-transitions.md) runs a shake, a red flash, an old TV switching off and a spin.

### Blend modes

The style's `blend` says how the layer combines with the layers below it:

| `blend` | The layer is | Cleared to | Use |
|---|---|---|---|
| `none` | copied over what is below | transparent | a layer that covers everything: the cheapest. Pixels it does not cover come out black |
| `blend` (default) | blended by its alpha | transparent | almost every layer |
| `add` | added to what is below | transparent | glow, light, fire, sparks |
| `mul` | multiplied into what is below | transparent | darkness and shadow: a transparent pixel leaves what is below as it was |
| `mod` | multiplies what is below by its colour | opaque white | tinting everything below: a sunset, night |

- **A layer is isolated.** Draws inside a `mul` or `mod` layer see only that layer's own pixels; the layer as a whole then acts on what is below it when combined.
- **A scene's layers combine onto that scene's picture**, not onto the scenes below. To dim the game under a pause menu, the pause scene draws a translucent rectangle first ([Scenes, pictures and transitions](./scene-pictures-and-transitions.md)).
- **Translucent drawing into a layer blends.** Layers are cleared to transparent and combined in premultiplied form, which the default `blend` leaves in them. Drawn with `none`, a translucent colour is kept unmultiplied and comes out too bright. See [Colour and blending](./colour-and-blending.md).

[Drawing tutorial, part 7](../../tutorial/drawing/07-blend-modes.md) adds firefly trails, colours a scene with a `mod` sunset and darkens its edges with a `mul` vignette.

### Effects

A style can also hold [mesh effects](./meshes-and-effects.md). The layer is then combined through a grid: the grid is laid where the flat fields put the layer, the effects move its corners in order, and the layer's texture is drawn through it.

```cpp
neutrino::wave_horizontal m_wobble{.amplitude = 4, .frequency = 2, .speed = 1};
neutrino::rotate_3d m_turn{.yaw_speed = 90, .shade = 0.5f};

level_scene() {
    style_of(m_board).effects = {std::ref(m_turn)};   // once: the style reads m_turn every frame
}

void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot&) override {
    m_turn.advance(dt);
    m_wobble.advance(dt);
    style_of(m_world).effects = {m_wobble};           // or a copy, set again when it changes
}
```

- **The scene owns its effects.** Change them in `fixed_update()`, so a paused scene's layers stand still. `{m_wobble}` gives the style a copy; `std::ref(m_turn)` makes it read the member.
- **The grid**, unset, is sized from the layer: ⌈9 × √(L / 128)⌉ cells each way, 9 to 256, where L is the larger side of the layer's rectangle in render units. That is 21 × 21 for a layer 640 units wide, enough for a layer turned in 3-D to stray under half a unit. Set `grid` for a wave over many rows.
- **One effect over several layers** is the same effect in each layer's style: on the same rectangle with the same grid they move alike, and a layer without it — a HUD — stays still.
- **Every corner's colour starts as the tint, its alpha as the opacity**, and the layer is drawn with its blend.
- **Checked when combined:** no effect is empty, the grid is 1 to 256 each way, and every corner is finite after the effects.

[Drawing tutorial, part 16](../../tutorial/drawing/16-layer-effects-and-transitions.md) wobbles a lake under a still HUD and turns a board over as a layer.

---

## UIs on layers

`declare_ui(config)` (with the UI built in) declares a layer for a [UI](../ui.md) ([Drawing tutorial, part 14](../../tutorial/drawing/14-ui-panel.md)), at its place in the declaration order, and draws the UI there after each `render()`. Its style moves, scales or fades the whole UI: `style_of(ui(m_ui).layer()).opacity = t`. The mouse is mapped through the layer's flat style fields, so a UI on a moved or scaled layer is still clicked where it shows. Effects are not undone for the mouse: a UI on a bent layer is clicked where the unbent layer would be.

---

## Pause, resize and device reset

- **A paused scene is still drawn.** A scene under one with `pauses_below` gets no `fixed_update()` but still renders, so its styles and effects stand still and its picture stays.
- **A hidden scene frees its every-frame layers.** A scene under one with `hides_below` is not drawn; its every-frame layers and picture give their textures back to the engine's pool until it shows again. Its on-demand layers keep theirs.
- **A resize** gives a layer that follows the scene's resolution a texture of the new size: an on-demand one then `needs_redraw`. A layer with a size of its own keeps its texture and is stretched as before.
- **A reset of the GPU** loses every layer's pixels. Every-frame layers are drawn again anyway; on-demand ones `needs_redraw`. Nothing else is needed.
- **`trim_texture_pool()`** destroys the textures the pool keeps for reuse, after a level with large layers, say.

---

## What layers cost

| Cost | When |
|---|---|
| a clear of the layer | at its first push in a frame (every-frame layers), and at `clear()` or `clear(color)` |
| a copy of the layer onto the picture | every frame it is combined; through a grid with effects |
| a texture | while it holds content; an on-demand layer always |
| a flush of the renderer's batch | at every push and pop |

A scene with layers also pays for its base layer — one clear a frame — whether it draws on it or not. With the default compositor, the base layer's texture is the scene's picture itself, so it costs no copy. A dozen full-screen layers are cheap on any GPU; a hundred pushes a frame are not.

---

## Common mistakes

- **Expecting call order between layers.** The HUD drawn first is still on top if it was declared last. To reorder layers, write a [compositor](./compositor.md).
- **Partially redrawing an on-demand layer that `needs_redraw`.** It holds nothing then; draw all of it.
- **Forgetting `clear()` on an on-demand layer.** New draws add to the old picture, so text drawn over old text smears.
- **Animating a style in `render()` with the frame's own clock.** It works, but a paused scene keeps animating. Change styles in `fixed_update()`.
- **Fading a scene by fading its base layer.** The base layer has no style. Draw what must fade on a declared layer.
- **Dimming the scenes below with a `mul` layer.** A layer sees only its own scene; draw a translucent rectangle instead.

---

## Next

- [The compositor](./compositor.md): combining layers your own way — twice, in strips, mirrored, through effects.
- [Scenes, pictures and transitions](./scene-pictures-and-transitions.md): how the scenes' pictures are stacked, overlays, and transitions between scenes.
- [Planning a game's picture](../../guides/planning-a-games-picture.md): which layers a game needs, worked through for three kinds of game.
