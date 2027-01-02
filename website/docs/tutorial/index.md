---
sidebar_position: 0
title: Tutorial
description: Three tutorial tracks — a platformer built one engine concept at a time, a drawing series, and Simplex programs.
---

# Tutorial

The tutorials come in three tracks, below. The first builds a small platformer from an empty
window up. Each step adds one capability and introduces exactly one part of the engine, so by the
end you have both a running game and a reason for every piece of it.

A platformer specifically, because it is what the engine's movement system is *for*: move-and-slide
against level geometry, standing on ground, one-way ledges you can jump up through, moving
platforms that carry you. Those are the parts hardest to discover from headers alone.

:::info[Steps 1 to 3]

The platformer has three steps: a window and a scene, one sprite, and moving it with the keyboard.
The [examples](https://github.com/devbrain/neutrino/tree/master/examples) in the repository are more
working code you can read and run — `sprite_demo` for sprites and animation, `map_viewer` for Tiled
maps.
:::

## Tutorial Tracks

Neutrino offers three tutorial tracks, depending on what you want to learn:

### 1. Platformer Tutorial (End-to-End Game)

A complete journey building a 2D platformer from an empty window up to moving platforms, one-way ledges, pickups, and audio.

| Step | You build | You learn |
|---|---|---|
| 1 | [A window and an empty scene](./step-01-window-and-scene.md) | The application, the frame loop, the scene stack |
| 2 | [One sprite on screen](./step-02-one-sprite.md) | Pictures cut from a sheet into an atlas, a sprite, an instance, and `draw_sprite` |
| 3 | [Moving it with the keyboard](./step-03-moving-with-keyboard.md) | The input snapshot; edges versus held state; flipping and switching sprites |

### 2. [Drawing Tutorial Series](./drawing/index.md) (Rendering Deep Dive)

A 16-part hands-on series focused entirely on 2D drawing: primitives, drawing order, the camera, render textures, colours, a scene's layers and compositor, lines and fills, a UI, meshes, and transitions:

| Part | You build | You learn |
|---|---|---|
| **1** | [Primitives & UI](./drawing/01-primitives-and-ui.md) | Player HUD, status gauges, and diagnostic physics gizmos |
| **2** | [Drawing Order](./drawing/02-drawing-order.md) | Declared layers, call order, and your own depth sort |
| **3** | [Camera & Parallax](./drawing/03-camera-and-parallax.md) | The painter's camera, smooth tracking and zoom, and parallax planes that line up |
| **4** | [Offscreen Render Textures](./drawing/04-render-textures.md) | `texture::compose()`, one picture drawn many times, and restorers |
| **5** | [Colors](./drawing/05-colors.md) | Mixing, premultiplied alpha, grayscale, additive light, brightness, and `color` ↔ `fcolor` |
| **6–12** | [Layers](./drawing/06-layers.md) to [The Night Lake](./drawing/12-night-lake.md) | A scene's layers: redraw modes, blend modes, shakes, scrolling, reflections, a pause overlay, and all of them in one scene |
| **13** | [Lines, Curves & Fills](./drawing/13-lines-curves-and-fills.md) | Wide lines with gradients, curves, and polygon fills |
| **14** | [A UI Panel](./drawing/14-ui-panel.md) | A declared UI, views, custom widgets, and input |
| **15** | [Meshes & Effects](./drawing/15-meshes-and-effects.md) | Pictures drawn through grids: waves, 3-D turns, a lens |
| **16** | [Layer Effects & Transitions](./drawing/16-layer-effects-and-transitions.md) | Layers bent by their style, and transitions between scenes |

### 3. [Simplex](./simplex/index.md) (One Class, Pixels on the CPU)

Two programs written the way the 1990s wrote them: a whole program in one class of the
[Simplex](../concepts/simplex.md) application, drawing every frame on a screen of pixels with a
palette:

| Part | You build | You learn |
|---|---|---|
| **1** | [A Starfield](./simplex/01-starfield.md) | A Simplex program: `on_create`, `on_update` and its screen; stars flown through 3-D with a perspective divide |
| **2** | [An Oldschool Intro](./simplex/02-intro.md) | A plasma, copper bars and a sine scroller: effects made by turning and recolouring palette entries, and fades |

## How this fits the rest of the docs

The tutorials are the **narrow path** — focused practical implementations chosen for teaching. Each step links to the [concept pages](../concepts/index.md) that explain the architectural reasoning, mathematics, and edge cases.

If you would rather read the wide architectural explanation first, start at
[The frame](../concepts/the-frame.md) or [Drawing](../concepts/drawing/index.md).
