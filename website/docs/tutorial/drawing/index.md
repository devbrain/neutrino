---
sidebar_position: 0
title: "Drawing Tutorial"
description: A hands-on guide to 2D rendering in Neutrino — immediate primitives, drawing order, the camera and parallax, offscreen render textures, colours, a scene's layers and compositor, lines, curves and fills, a UI panel, meshes with effects, and layer effects with scene transitions.
---

# Drawing Tutorial

Rendering in games is much more than putting a sprite on screen. Real games need:
- **Heads-up displays (HUDs)**, health bars, radar sweeps, and diagnostic physics overlays.
- **Depth sorting** in 2.5D, isometric, and top-down scenes so actors, trees, and ground decals layer naturally without Z-fighting.
- **Camera projection** with smooth tracking, zoom, and parallax backgrounds that never drift out of alignment.
- **Offscreen composition** to bake static or procedural scenery once and blit it cheaply each frame.
- **Layers** that fade, shake, scroll, glow and reflect, combined by a compositor the scene can replace.

This tutorial series teaches Neutrino's rendering architecture from the ground up through practical, working C++20 code.

:::tip[Companion Concept Pages]
While these tutorials focus on practical, step-by-step implementation, the theory and engine mechanics are explained in:
- **[Drawing concept pages](../../concepts/drawing/index.md)** — the painter, shapes, pictures and textures, text, colour, the camera, meshes, layers, the compositor and transitions
- **[Coordinate Spaces Concept Page](../../concepts/coordinate-spaces.md)** — window space, render space, and world space
- **[Sprites Concept Page](../../concepts/sprites.md)** — atlases, sprites, and the instances a game plays
:::

---

## The Roadmap

```mermaid
flowchart TB
    subgraph Basics ["Drawing"]
        direction LR
        P1["<b>Part 1: Primitives & UI</b><br/>Immediate shapes, lines, colors,<br/>and HUD overlays"]
        P2["<b>Part 2: Drawing Order</b><br/>Declared layers, call order,<br/>and your own depth sort"]
        P3["<b>Part 3: Camera & Parallax</b><br/>A painter camera, smooth zoom,<br/>and parallax planes that line up"]
        P4["<b>Part 4: Render Textures</b><br/>One picture drawn many times,<br/>a minimap, and restorers"]
        P5["<b>Part 5: Colors</b><br/>Mixing, brightness, grayscale,<br/>and float colour maths"]
        P1 --> P2 --> P3 --> P4 --> P5
    end
    subgraph Layers ["A scene's layers"]
        direction LR
        P6["<b>Part 6: Layers</b><br/>Declared layers, kept or redrawn,<br/>a resolution of their own"]
        P7["<b>Part 7: Blend Modes & Trails</b><br/>add, mul and mod layers,<br/>trails by fading"]
        P8["<b>Part 8: Shake & Transitions</b><br/>Layers moved, scaled and turned<br/>by their style"]
        P9["<b>Part 9: Scrolling Layers</b><br/>A compositor of your own,<br/>wrapped parallax planes"]
        P10["<b>Part 10: Reflection & Haze</b><br/>One layer drawn again in strips:<br/>a mirror, ripples, heat haze"]
        P11["<b>Part 11: A Pause Overlay</b><br/>A second scene that stops the lake<br/>and shows its picture on a card"]
        P12["<b>Part 12: The Night Lake</b><br/>Parts 6–11 in one scene,<br/>one compositor"]
        P6 --> P7 --> P8 --> P9 --> P10 --> P11 --> P12
    end
    subgraph Beyond ["Shapes, UI and effects"]
        direction LR
        P13["<b>Part 13: Lines, Curves & Fills</b><br/>Wide lines with gradients,<br/>curves, and polygon fills"]
        P14["<b>Part 14: A UI Panel</b><br/>A declared UI, views,<br/>custom widgets, and input"]
        P15["<b>Part 15: Meshes & Effects</b><br/>Pictures drawn through grids:<br/>waves, 3-D turns, a lens"]
        P16["<b>Part 16: Layer Effects & Transitions</b><br/>Layers bent by their style,<br/>a melt between two scenes"]
        P13 --> P14 --> P15 --> P16
    end
    Basics --> Layers --> Beyond
```

| Part | Title | What you build | Key engine APIs |
|---|---|---|---|
| **1** | [**Primitives & UI**](./01-primitives-and-ui.md) | A complete player status HUD, diagnostic shape gizmos, and custom line styles | `painter.hh`, `draw_rect_fill`, `draw_line_aa`, `draw_arrow`, `draw_cross` |
| **2** | [**Drawing Order**](./02-drawing-order.md) | A top-down floor where walkers pass behind and in front of trees, with shadows under them, a spark over them and a HUD on top; Tab switches to plain call order | `declare_layer`, `WITH_LAYER`, call order, `std::stable_sort`, `draw_picture`, `anchor::bottom_centre` |
| **3** | [**Camera & Parallax**](./03-camera-and-parallax.md) | A wide world the camera follows smoothly and zooms, with clouds and hills scrolling slower behind it and a HUD that stays put | `camera`, `set_camera`, `with_parallax`, `parallax_rest`, `WITH_STATE`, `visible_world_bounds`, `draw_picture(world_pos)` |
| **4** | [**Offscreen Render Textures**](./04-render-textures.md) | Six drones from one picture, each turned and tinted, and a minimap drawn small; each texture restored after a GPU reset | target `texture`, `compose()`, `draw_texture()`, `on_lost()` |
| **5** | [**Colors**](./05-colors.md) | A six-row colour lab: gradients, premultiplied alpha, grayscale, additive light, brightness ramps, float colour maths | `color`, `fcolor`, `colors::`, `mix`, `lerp`, `premultiply`, `to_grayscale`, `+`, `*` |
| **6** | [**Layers**](./06-layers.md) | A night lake in three layers: scenery drawn once, a boat redrawn every frame at 320×180, a HUD redrawn only when its speed changes | `declare_layer`, `layer_settings`, `redraw_mode`, `WITH_LAYER`, `needs_redraw`, `clear` |
| **7** | [**Blend Modes and Trails**](./07-blend-modes.md) | Firefly trails added to the night, a sunset that colours everything below it, a vignette that darkens the edges | `layer_style::blend`, `blend_mode::add` / `mul` / `mod`, `style_of(id).opacity` |
| **8** | [**Shake and Transitions**](./08-shake-and-transitions.md) | A hit that shakes the picture and flashes it red, an old TV switching off, a spin about the boat | `style_of`, `offset`, `tint`, `layer_scale`, `rotation_degrees`, `pivot` |
| **9** | [**Scrolling Layers**](./09-scrolling-layers.md) | Mountains and hills scrolling at speeds of their own past a sailing boat, wrapping for ever | `set_compositor`, `composition::draw_layer(id, style)`, `source`, `destination` |
| **10** | [**Reflection and Haze**](./10-reflection-and-haze.md) | The hills and sky reflected in the lake, rippling in strips, and the land wavering in a heat haze | `composition::draw_layer(id, style)`, `source`, `destination`, `flip_mode::vertical`, `opacity`, `tint` |
| **11** | [**A Pause Overlay**](./11-pause-overlay.md) | P pauses the lake: a veil dims it, and the frozen lake shows on a bobbing card | `push_scene`, `pop_scene`, `scene_flags::pauses_below`, `composition::below()`, `draw_texture` |
| **12** | [**The Night Lake**](./12-night-lake.md) | Parts 6 to 11 in one scene: eight layers, parallax, reflections, haze, trails, a sunset and a vignette, a shake and transitions moving a thousand pieces as one | one compositor, `layer_style::pivot`, `layer_scale`, `blend_mode::add` / `mod` / `mul`, `needs_redraw`, `clear` |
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

The cards are a UI, so the launcher is built with the CMake option `NEUTRINO_NEUTRINO_ENABLE_UI`, which is on by default. Parts 2 and 3 are programs of their own, outside the launcher: `neutrino_tutorial_drawing_02_order` and `neutrino_tutorial_drawing_03_camera`. Each opens its part directly, and Escape quits it.

---

## Prerequisites

Before starting this series, you should be familiar with:
1. Setting up a Neutrino application and scene ([Tutorial Step 1](../step-01-window-and-scene.md)).
2. Cutting pictures from a sheet into an atlas, and drawing a sprite ([Tutorial Step 2](../step-02-one-sprite.md)).
3. The distinction between **render space** (fixed design canvas, e.g. 640 × 360) and **window space** (the window's own coordinates, in window points; on a HiDPI display a point can be several physical pixels). See [Coordinate spaces](../../concepts/coordinate-spaces.md).

Let's begin with **[Part 1: Primitives & UI](./01-primitives-and-ui.md)**!
