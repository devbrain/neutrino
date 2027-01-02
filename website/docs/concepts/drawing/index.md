---
title: Drawing
description: How a neutrino game draws — the painter, a scene's layers and compositor, the CPU canvas, the scenes stacked in the window, and transitions — and a map of the pages that explain each part.
---

# Drawing

Everything a neutrino game shows is drawn through one interface, the **painter**: shapes, lines, atlas pictures, sprites, text, textures and meshes. The painter draws in **immediate mode**: a call draws when it is called, nothing is recorded, and what is drawn later lies on top. Around that simple core the engine adds what immediate mode lacks:

- **Painter state**: the colour, blend mode, line style, clip and camera every draw reads. Each scene has its own.
- **Layers**: pictures a scene declares ahead of time and draws into in any order. Each can be kept between frames, given its own resolution, and faded, moved, turned or bent as a whole.
- **A compositor**: the function that combines a scene's layers into its picture after `render()`. The default stacks them in declaration order; a scene can write its own.
- **Scenes and transitions**: the engine stacks the visible scenes' pictures in the window, and a transition draws the old picture over the new scene while one scene changes into another.

Beside the painter's GPU targets stands the **canvas**: a picture of pixels on the CPU, indexed with a palette or RGBA, kept until the program changes it. The program draws on it with its own members, or binds it with `WITH_TARGET` so the painter's shapes, lines and fills land on it, and `present()` shows it. See [The canvas and palettes](./canvas.md).

A [Simplex](../simplex.md) program does not use the painter: it draws on its one screen with its own members, and the painter's calls are refused in its callbacks.

This page shows how the parts fit together and where each one is explained.

---

## The path of a frame

```mermaid
flowchart TD
    FU["fixed_update()<br/><i>the game moves things,<br/>changes layer styles</i>"]
    R["render()<br/><i>draw calls, in call order</i>"]
    T{"Where does a<br/>draw go?"}
    BT["a texture bound with<br/>WITH_TARGET / compose()"]
    BC["a canvas bound with<br/>WITH_TARGET<br/><i>on the CPU, until present()</i>"]
    PL["the layer pushed last<br/>(WITH_LAYER / push_layer)"]
    BL["the base layer<br/><i>(scene with layers)</i>"]
    CV["the scene's picture<br/><i>(scene without layers)</i>"]
    C["the compositor<br/><i>layers combined, each with its style</i>"]
    P["the scene's picture"]
    S["the scenes stacked<br/><i>bottom to top, by their flags</i>"]
    TR["a running transition<br/><i>the old picture over the new scene's</i>"]
    W["the window"]

    FU --> R --> T
    T -->|bound texture| BT
    T -->|bound canvas| BC
    T -->|layer pushed| PL
    T -->|no layer pushed| BL
    T -->|no layers declared| CV
    PL --> C
    BL --> C
    C --> P
    CV --> P
    P -->|the new scene, during a transition| TR
    TR --> S
    P --> S --> W
```

1. **`fixed_update()` changes the game**, its sprites and its camera, and the styles of its layers: a shake is `style_of(m_world).offset = ...`, a fade is `style_of(m_menu).opacity = ...`. Nothing is drawn there.
2. **`render()` draws.** Each call goes to the current target: a texture or a canvas bound with `WITH_TARGET`, the one bound last, else the layer pushed last, else the scene's base layer. A scene that declares no layer draws straight onto its picture. A canvas takes the shapes, lines, fills and `clear()`; pictures, sprites, text, textures, geometry and meshes need a GPU target.
3. **The compositor combines the layers** onto the scene's picture, after `render()` returns. By default it draws each layer with content in declaration order, with its own style.
4. **A transition**, while one runs, draws the window's last frame before the change onto the new scene's picture, after its compositor.
5. **The engine stacks the scenes' pictures** in the window, bottom to top: a scene with `hides_below` covers what is below, an overlay is blended over it. The pinned scene comes last, over everything, a running transition included.

---

## Choosing the tool

| You want | Use | Page |
|---|---|---|
| A shape, a line, a bar, a debug marker | the primitives, `line_params` for wide lines, `fill_polygon` | [Shapes and lines](./shapes-and-lines.md) |
| A picture from an atlas, a sprite's frame | `draw_picture`, `draw_sprite`, `quad_params` | [Pictures and textures](./pictures-and-textures.md) |
| Something drawn once and reused | a `texture`: `compose()`, `WITH_TARGET` | [Pictures and textures](./pictures-and-textures.md#textures) |
| Pixels from the CPU: a plasma, fire, a screen of palette entries, palette cycling | a canvas: `indexed_canvas`, `rgba_canvas`, `WITH_PIXELS`, `present()`; the palettes | [The canvas and palettes](./canvas.md) |
| Words on screen | a `font`, `draw_text`, `measure`, `wrap` | [Text](./text.md) |
| Translucency, light, darkness, colour maths | `color`, `fcolor`, the blend modes | [Colour and blending](./colour-and-blending.md) |
| A world bigger than the screen | `camera`, `world_pos`, `with_parallax`, `visible_world_bounds` | [The camera](./camera.md) |
| A picture bent: a wave, a 3-D turn, a lens | `draw_mesh` and the mesh effects | [Meshes and effects](./meshes-and-effects.md) |
| The colour, blend or clip set for a block, then put back | the painter state, `WITH_STATE` | [The painter](./painter.md#the-painter-state) |
| A HUD over the world whatever the call order; a part that fades, shakes or turns | declared layers, `style_of` | [Layers](./layers.md) |
| A picture kept between frames | an on-demand layer, `needs_redraw` | [Layers](./layers.md#every-frame-or-on-demand) |
| Pixel art under crisp text | a layer with a size of its own | [Layers](./layers.md#a-resolution-of-its-own) |
| A layer drawn twice, a reflection, split screen | a compositor of your own | [The compositor](./compositor.md) |
| A pause screen over the frozen game, a fade between scenes | scene flags, `below()`, transitions | [Scenes, pictures and transitions](./scene-pictures-and-transitions.md) |

---

## Vocabulary

| Term | Meaning |
|---|---|
| **painter** | the drawing interface: the free functions of `<neutrino/video/painter.hh>` and the state they read. There is one, and it draws for the scene the engine is calling into |
| **painter state** | what every draw reads: draw colour, blend mode, line style, clip, camera. Each scene has its own |
| **target** | where draws go now: a bound texture or canvas, a pushed layer, the base layer, or the scene's picture |
| **canvas** | a picture of pixels on the CPU (`indexed_canvas`, `rgba_canvas`), drawn with its members or the painter's shapes, shown by `present()` |
| **layer** | a picture a scene declares with `declare_layer`; drawing goes to it while it is pushed |
| **base layer** | the bottom layer of a scene with layers, made by its first `declare_layer`; drawing with no layer pushed goes there. It has no style |
| **layer style** | how a layer is drawn when combined: blend, opacity, tint, offset, scale, rotation, flip, source, destination, effects |
| **redraw mode** | `every_frame`: a layer cleared at its first push each frame; `on_demand`: kept between frames |
| **compositor** | the function that draws a scene's layers onto its picture after `render()` |
| **composition** | what a compositor is given: the layers, their textures, and the pictures of the scenes below |
| **the scene's picture** | what the window shows of a scene; the engine stacks the pictures by the scenes' flags |
| **render units** | the coordinates draws use: the logical size the application asked for, `640 × 360` say, whatever the window's size |

The [Coordinate spaces](../coordinate-spaces.md) page explains render units, window points and world positions.

---

## Rules that hold everywhere

- **Draw in `render()`.** Change things in `fixed_update()`. A paused scene's `fixed_update()` is not called, so what it animates there stands still, and its picture is drawn as it is.
- **Drawing needs a scene.** The painter works during the calls the engine makes into a scene and fails in a scene's constructor, in `ready()` and in `teardown()`. Bake textures in `on_enter()` or later. A canvas's own members draw at any time.
- **What is drawn later lies on top**, within a target. Between layers, the compositor decides.
- **Wrong arguments throw; renderer failures are logged.** A NaN position, an empty font or a layer of another scene is a bug and fails at the call. A draw SDL refuses is logged and counted, and the game goes on.
- **Push and pop in pairs.** Every `push_layer` and `push_state` made in a call into a scene is popped before it returns; `WITH_LAYER`, `WITH_STATE` and the `scoped_*` functions do it for you.

---

## Where to go next

- **New to drawing in neutrino:** read [The painter](./painter.md), then work through the [Drawing tutorial](../../tutorial/drawing/index.md), which builds a scene for each part.
- **Planning a game's screens:** read [Layers](./layers.md), then [Planning a game's picture](../../guides/planning-a-games-picture.md), which works through a strategy map, a puzzle board and an arcade game.
- **Drawing pixel by pixel, with a palette:** read [The canvas and palettes](./canvas.md); the [Simplex tutorial](../../tutorial/simplex/index.md) draws a starfield and an oldschool intro on a Simplex screen.
- **Solving one problem:** the [How-to guides](../../howto/index.md) answer common tasks — health bars, fog of war, minimaps, selection boxes, screen shake, pause screens — each with its code.
