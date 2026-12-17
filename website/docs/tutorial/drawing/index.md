---
sidebar_position: 0
title: "Drawing Tutorial"
description: A hands-on guide to 2D rendering in Neutrino — immediate primitives, depth sorting, look-at cameras, parallax, offscreen render textures, colours, lines, curves and fills, a UI panel, meshes with effects, and layer effects with scene transitions.
---

# Drawing Tutorial

Rendering in games is much more than putting a sprite on screen. Real games need:
- **Heads-up displays (HUDs)**, health bars, radar sweeps, and diagnostic physics overlays.
- **Depth sorting** in 2.5D, isometric, and top-down scenes so actors, trees, and ground decals layer naturally without Z-fighting.
- **Camera projection** with smooth tracking, zoom, and parallax backgrounds that never drift out of alignment.
- **Offscreen composition** to bake static or procedural scenery once and blit it cheaply each frame.

This tutorial series teaches Neutrino's rendering architecture from the ground up through practical, working C++20 code.

:::note[Parts 6–12]
Drawing tutorials 6–12 (`tutorials/drawing/06_layers.cc` to `12_night_lake.cc`) show one layer technique each — declared layers, blend modes and trails, shakes and transitions, scrolling layers, reflections and haze, a pause overlay — and put them together in one scene. They have no pages yet; the [Drawing concept page](../../concepts/drawing.md#6-layers-and-the-compositor) describes what they use.
:::

:::tip[Companion Concept Pages]
While these tutorials focus on practical, step-by-step implementation, the theory and engine mechanics are explained in:
- **[Drawing Concept Page](../../concepts/drawing.md)** — immediate primitives, depth-sorted batches, and render textures
- **[Coordinate Spaces Concept Page](../../concepts/coordinate-spaces.md)** — window space, render space, and world space
- **[Sprites Concept Page](../../concepts/sprites.md)** — definitions, GPU sets, and runtime playheads
:::

---

## The Roadmap

```mermaid
flowchart LR
    P1["<b>Part 1: Primitives & UI</b><br/>Immediate shapes, lines, colors,<br/>and HUD overlays"]
    P2["<b>Part 2: Batches & Ordering</b><br/>Depth sorting, draw layers,<br/>and tie-breaking"]
    P3["<b>Part 3: Camera & Parallax</b><br/>Look-at tracking, zoom,<br/>and multi-plane parallax"]
    P4["<b>Part 4: Render Textures</b><br/>One picture drawn many times,<br/>a minimap, and restorers"]
    P5["<b>Part 5: Colors</b><br/>Mixing, brightness, grayscale,<br/>and float colour maths"]
    P13["<b>Part 13: Lines, Curves & Fills</b><br/>Wide lines with gradients,<br/>curves, and polygon fills"]
    P14["<b>Part 14: A UI Panel</b><br/>A declared UI, views,<br/>custom widgets, and input"]
    P15["<b>Part 15: Meshes & Effects</b><br/>Pictures drawn through grids:<br/>waves, 3-D turns, a lens"]
    P16["<b>Part 16: Layer Effects & Transitions</b><br/>Layers bent by their style,<br/>a melt between two scenes"]

    P1 --> P2 --> P3 --> P4 --> P5 --> P13 --> P14 --> P15 --> P16
```

| Part | Title | What you build | Key engine APIs |
|---|---|---|---|
| **1** | [**Primitives & UI**](./01-primitives-and-ui.md) | A complete player status HUD, diagnostic shape gizmos, and custom line styles | `painter.hh`, `draw_rect_fill`, `draw_line_aa`, `draw_arrow`, `draw_cross` |
| **2** | [**Batches & Ordering Bands**](./02-batches-and-ordering.md) | A top-down multi-entity scene with Y-sorting, shadows, characters, and spell effects | `sprite_batch`, `draw_layer`, `plan()`, `flush()` |
| **3** | [**Camera & Parallax**](./03-camera-and-parallax.md) | A scrolling world with smooth player tracking, zoom controls, and 3-plane parallax | `camera`, `to_screen()`, `visible_cell_range` |
| **4** | [**Offscreen Render Textures**](./04-render-textures.md) | Six drones from one picture, each turned and tinted, and a minimap drawn small; each texture restored after a GPU reset | target `texture`, `compose()`, `draw_texture()`, `on_lost()` |
| **5** | [**Colors**](./05-colors.md) | A six-row colour lab: gradients, premultiplied alpha, grayscale, additive light, brightness ramps, float colour maths | `color`, `fcolor`, `colors::`, `mix`, `lerp`, `premultiply`, `to_grayscale`, `+`, `*` |
| **13** | [**Lines, Curves & Fills**](./13-lines-curves-and-fills.md) | A brix-style board: pulsing lasers and a cursor in one call each, polygon gems, a Bézier beam you drag | `line_params`, `draw_line`, `draw_polyline`, `draw_rect`, `cubic_bezier`, `ellipse`, `fill_polygon` |
| **14** | [**A UI Panel**](./14-ui-panel.md) | A scrolling world map with a Windows 3.1-style panel: a minimap from a layer, bevelled buttons, a compass, a name field | `declare_ui`, `ui_view`, `nkx::custom_widget`, `draw_in`, `WITH_UI` |
| **15** | [**Meshes & Effects**](./15-meshes-and-effects.md) | A waving flag, a card flip with shading, a lens over a map, heat haze over a layer, a board turned in 3-D | `draw_mesh`, `mesh_params`, `per_corner`, `rotate_3d`, `wave_horizontal`, `pinch_punch` |
| **16** | [**Layer Effects & Transitions**](./16-layer-effects-and-transitions.md) | The night lake wobbling under a still HUD, brix's board turned as a layer, and the two switched through each transition, Doom's melt among them | `layer_style::effects`, `grid`, `replace_scene(next, t)`, `crossfade`, `fade_through`, `wipe`, `slide`, `melt` |

---

## Running the parts

The parts run in one program, the tutorials' launcher. `neutrino_tutorials` shows a card for each part: click one, or choose it with the arrows or Tab and press Enter. The cards scroll, with the mouse wheel or as the arrows move along them. Escape in a part goes back to the cards, and Escape on the cards quits. `neutrino_tutorials 6` opens part 6 at once.

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials
```

The cards are a UI, so the launcher is built with the CMake option `NEUTRINO_NEUTRINO_ENABLE_UI`, which is on by default. Parts 2 and 3 draw with the sprite API, which is being redone; until then they are programs of their own, `neutrino_tutorial_drawing_02_batches` and `neutrino_tutorial_drawing_03_camera`.

---

## Prerequisites

Before starting this series, you should be familiar with:
1. Setting up a Neutrino application and scene ([Tutorial Step 1](../step-01-window-and-scene.md)).
2. Loading sprites and defining visual frames ([Tutorial Step 2](../step-02-one-sprite.md)).
3. The distinction between **render space** (fixed design canvas, e.g. 640 × 360) and **window space** (physical OS pixels). See [Coordinate spaces](../../concepts/coordinate-spaces.md).

Let's begin with **[Part 1: Primitives & UI](./01-primitives-and-ui.md)**!
