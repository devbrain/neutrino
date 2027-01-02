---
title: The painter
description: Neutrino's immediate-mode painter — when and where a draw call draws, the coordinate types it takes, the painter state every draw reads and how to scope it, the error model, and what drawing costs.
---

# The painter

The painter is the drawing interface of neutrino: the free functions in `<neutrino/video/painter.hh>` (`draw_rect_fill`, `draw_picture`, `draw_texture`, `draw_mesh` and the rest), `draw_sprite` in `<neutrino/video/sprite.hh>`, `draw_text` in `<neutrino/video/text.hh>`, and the state they all read. This page explains how it behaves as a whole. The draw calls themselves are on the pages that follow it.

```cpp
#include <neutrino/video/painter.hh>   // the whole painter: state, camera, draw calls, layers

void render() override {
    neutrino::draw_rect_fill(neutrino::rect{0, 0, 640, 360}, neutrino::colors::midnight_blue);
    neutrino::draw_circle_fill(neutrino::render_pos{320, 180}, 40.0f, neutrino::colors::gold);
}
```

---

## Immediate mode

A draw call draws when it is called. Nothing is recorded, sorted or replayed:

- **Call order is drawing order.** Within one target, what is drawn later lies on top. Order between whole planes of a scene — the world under the HUD — comes from [layers](./layers.md); order by depth — a walker in front of a tree — from the game's own sort ([Drawing order](#drawing-order)).
- **One call is one draw.** A wide polyline with its dashes, a filled polygon, a mesh with all its cells: each reaches the renderer together, so a translucent shape is blended once.
- **The game owns its data.** There is no scene graph and no sprite list: what exists in the game is in the game's own containers, and `render()` walks them. Drawing never changes them: a sprite instance is advanced in `fixed_update()`, and drawing it only reads it.

SDL merges consecutive draws that share a texture and a blend mode into one GPU call, on every hardware renderer. Drawing a hundred tiles of one atlas in a row is therefore cheap without any batching code in the game.

---

## When you can draw

The painter draws for the **current scene**: the scene the engine is calling into. A scene is current during every call the engine makes into it — `on_enter()`, `on_exit()`, `fixed_update()`, `handle_event()`, `render()`, its compositor, `on_pause()`, `on_resume()`, `on_resize()`. Outside those calls there is no scene, and a draw call or a painter state call fails:

| Where | Painter calls |
|---|---|
| a scene's `render()` | yes: this is where a scene draws |
| a scene's `on_enter()` and later calls | yes: the place to bake a texture with `compose()` |
| a scene's compositor | yes: it draws onto the scene's picture |
| a scene's constructor | no: the scene is not on the stack yet |
| `application::ready()`, `teardown()` | no: no scene is current |
| a texture's `on_lost` restorer | yes, with a painter state of its own (the defaults) |

Draw what the player sees in `render()`, and only change things elsewhere. `render()` runs once per frame. `fixed_update()` runs at the simulation's fixed rate, zero, one or several times a frame, and not at all while the scene is paused, so a picture drawn there would flicker or vanish.

---

## Where a draw goes

Every draw call goes to the **current target**:

1. A texture bound with `WITH_TARGET(tex)`, `tex.bind()` or `tex.compose(...)`, or a canvas bound with `WITH_TARGET(canvas)` or `canvas.bind()`, if one is: the one bound last.
2. Otherwise the layer pushed last with `WITH_LAYER(id)`, `push_layer(id)` or `scoped_layer(id)`.
3. Otherwise, in a scene that declared layers, its **base layer**.
4. Otherwise, in a scene without layers, the scene's picture.

```cpp
void render() override {
    draw_backdrop();                 // the base layer: no layer pushed
    WITH_LAYER(m_world) {
        draw_world();                // the world layer
        WITH_TARGET(m_minimap) {
            draw_minimap();          // the minimap texture, in its own pixels
        }
        draw_more_world();           // the world layer again
    }
}
```

Bindings nest and end in reverse order. Inside a texture or a canvas, coordinates are its own pixels: `(0, 0)` is its top-left. Inside a layer that mirrors the screen they are render units, as on the screen; inside a layer with a size of its own they are its own pixels ([Layers](./layers.md#a-resolution-of-its-own)).

**A canvas** is a picture of pixels on the CPU ([The canvas and palettes](./canvas.md)). Bound as the target, it takes the painter's shapes, lines and fills, drawn on its pixels under the painter state — the colour, blend, line style and clip — and the pixel snap. On an indexed canvas a colour becomes the nearest palette entry. What only a GPU target takes throws there: pictures, sprites, textures, text, `draw_geometry`, meshes, layers, and lines whose colour changes across or along them. `present()` then shows the canvas on the GPU target.

```cpp
WITH_TARGET(m_screen, neutrino::colors::black) {      // an rgba_canvas, cleared to black
    neutrino::draw_circle_fill(80, 50, 20, neutrino::colors::gold);
}
m_screen.present();                                   // stretched over the whole render area
```

---

## Coordinates

Draw calls take positions in **render units**: the logical size the application asked for — `640 × 360`, say — whatever the window's size and pixel density. The engine maps render units to the window's pixels, with letterbox bars if the aspect differs ([Coordinate spaces](../coordinate-spaces.md)).

Each draw takes three kinds of position:

| Type | Meaning | Example |
|---|---|---|
| `point`, `rect` | whole render pixels | `draw_rect_fill(rect{8, 8, 100, 12}, c)` |
| `render_pos`, `render_rect` | render units with fractions | `draw_circle_fill(render_pos{x, y}, r, c)` |
| `world_pos` | a place in the game's world, through the [camera](./camera.md) | `draw_sprite(world_pos{x, y}, hero)` |

- **Fractions are kept.** SDL draws in floats, so a `render_pos` of `10.5` under a 3× window lands between physical pixels, and slow motion is smooth. The integer overloads forward to the float ones.
- **Spell the float types out.** A braced `{x, y}` picks the integer overload, so `draw_point({1, 2})` stays unambiguous: write `render_pos{x, y}` for fractions.
- **Pixel art can snap.** `application_config::snap = pixel_snap::logical`, or `set_pixel_snap(pixel_snap::logical)` at any time, rounds positions, edges and sprite extents to whole logical pixels, so a sprite moving slowly does not show uneven pixel widths. `pixel_snap::off`, the default, keeps fractions.
- **Circles and triangles are whole pixels.** Their rasterizers work in integers, so `draw_circle` and `draw_circle_fill` round their centre and radius, and `draw_triangle` and `draw_triangle_fill` their corners, whatever the snap. For a smooth circle, fill an [`ellipse`](./shapes-and-lines.md#curves) with `fill_polygon`; for a triangle at fractions, fill its three corners with `fill_polygon`.
- **The type picks the camera.** A draw at a `world_pos` goes through the camera; a draw at a `point` or a `render_pos` does not. The world and a HUD can share a layer and a camera without any switch.

`render_size()` gives the render size: the logical size under a logical presentation, otherwise the window's pixel size.

---

## The painter state

Five things are **painter state**: what every draw reads unless the call says otherwise.

| Field | Set with | Default | Read by |
|---|---|---|---|
| `draw_color` | `set_draw_color(c)` | opaque black | draws not given a colour |
| `blend` | `set_draw_blend_mode(m)` | `blend_mode::blend` | every draw, textures included |
| `line` | `set_line_style(s)` | solid | `draw_line`, `draw_line_thick`, `draw_arrow`, `draw_cross`, wide lines |
| `clip` | a state pushed with `clip` set | none | every draw: nothing outside it is drawn |
| `camera` | `set_camera(c)` | none | draws at a `world_pos` |

```cpp
neutrino::set_draw_color(neutrino::colors::white);
neutrino::draw_point(10, 10);                                    // white
neutrino::draw_line(0, 0, 50, 50, neutrino::colors::green);      // green, this call only
neutrino::draw_point(12, 10);                                    // white again
```

- **A colour given to a call is for that call.** The overloads that take a trailing `color` leave the draw colour alone.
- **Each scene has its own state.** A new scene starts from the defaults. What it sets stays until it changes it, from frame to frame and from call to call, and never reaches another scene.
- **Getters** return values: `get_draw_color()`, `get_draw_blend_mode()`, `get_line_style()`, and `get_painter_state()` for all five.
- **A layer push does not touch the state.** A layer is *where* draws go, the state *how*. Pushing the HUD layer keeps the world's colour and camera.

### Saving and restoring

A helper that changes the state should put it back, so its caller does not draw in its colour afterwards. The painter keeps a stack of saved states:

```cpp
void draw_selection(neutrino::rect r) {
    WITH_STATE() {                                         // saved here...
        neutrino::set_draw_blend_mode(neutrino::blend_mode::add);
        neutrino::draw_rect(r, neutrino::colors::yellow);
    }                                                      // ...restored here
}
```

| Call | Does |
|---|---|
| `push_state()` | saves the state; changes nothing |
| `push_state(s)` | saves the state, then makes `s` the state |
| `pop_state()` | restores the state the last push saved |
| `scoped_state()`, `scoped_state(s)` | a push, popped when the returned scope ends, also on an exception |
| `WITH_STATE() { ... }`, `WITH_STATE(s) { ... }` | the same for a block, also on `return`, `break` or an exception |

- `push_state(neutrino::painter_state{})` gives a helper the defaults whatever its caller set.
- **Every push is popped in the call that made it.** A `render()`, an update or an event handler that returns with a state still pushed fails, after the push is undone.
- **State pushes and layer pushes are independent**: each restores only its own, so they can interleave.
- **Do not put a semicolon after `WITH_STATE(...)`**: the scope would end before the block. GCC warns (`-Wempty-body`); Clang does not.

### The clip

The clip is the one field without a setter of its own. Set it on a copy of the state and push the copy:

```cpp
void draw_panel(neutrino::rect area) {
    neutrino::painter_state s = neutrino::get_painter_state();
    s.clip = area;                                   // nothing outside `area` is drawn
    WITH_STATE(s) {
        neutrino::draw_rect_fill(area, neutrino::color{0, 0, 0, 160});
        draw_long_list(area);                        // rows past the bottom are cut off
    }
}
```

The clip belongs to the painter, not to a target: it applies to whichever layer, texture or canvas is bound, in that target's coordinates. A clip set on the raw renderer by a UI backend is kept while the painter has none.

### The line style

`line_style` dashes or dots the lines that read it:

```cpp
neutrino::set_line_style(neutrino::line_style::dashed(6, 3));            // 6 on, 3 off
neutrino::draw_line(neutrino::point{0, 0}, neutrino::point{200, 0});    // dashed
neutrino::set_line_style(neutrino::line_style::dotted(4));              // a dot every 4 pixels
neutrino::set_line_style(neutrino::line_style::solid());                // solid again
```

The lengths are in render pixels along the line, from its first point. A length the pattern uses that is not finite or is under one pixel throws, so every pattern ends. `draw_line_dashed` and `draw_line_dotted` dash one line without touching the style.

`line_style::offset`, the last argument of `dashed(dash, gap, offset)` and `dotted(spacing, offset)`, is how far into its pattern a line starts: with an offset of 3, a dashed line starts 3 pixels into its first dash. Raising it moves the dashes or dots toward the line's start, lowering it toward its end, so changing it every frame makes marching ants. Any finite value is taken, negative too, modulo the pattern's period (dash and gap, or the spacing); one that is not finite throws.

```cpp
neutrino::set_line_style(neutrino::line_style::dashed(4, 4, m_ants));   // m_ants grows in fixed_update()
neutrino::draw_rect(m_selection, neutrino::line_params{});              // a dashed border that crawls
```

---

## Drawing order

Immediate mode leaves order to you, and gives three tools, each for a different kind of order:

| Order between | Comes from | Example |
|---|---|---|
| **Planes** of the scene | declared layers: the order of `declare_layer`, whatever order they are drawn in | the world, then the HUD over it |
| **Categories** within a plane | call order | the floor, then shadows, then what stands on the floor, then sparks |
| **Depth** within a category | the game's own sort | trees and walkers sorted by where their feet are |

```cpp
std::vector <standing> list = collect_trees_and_walkers();
std::stable_sort(list.begin(), list.end(),
                 [](const standing& a, const standing& b) { return a.feet.y < b.feet.y; });
for (const standing& s : list) {
    neutrino::draw_picture(s.feet, m_sheet.address(s.picture));
}
```

A **stable** sort keeps things at the same depth in the order they were listed, so two walkers on one row do not flicker. Do not fake categories by adding constants to the depth (`y + 1000` for particles): once the map is taller than the constant, the categories mix. [Drawing tutorial, part 2](../../tutorial/drawing/02-drawing-order.md) runs a scene that switches between the sorted order and plain call order.

---

## Errors and failures

The painter tells two kinds of trouble apart:

| Trouble | Example | What happens |
|---|---|---|
| **A bug in the calling code** | a NaN position, a scale of 0, a line width of −1, an unknown font, a layer of another scene, a draw outside a scene, a `pop_state()` with nothing pushed | the call throws. In a scene's call, the [application ends](../scenes.md#a-scene-that-throws-ends-the-application), naming the cause |
| **The renderer refuses a draw** | SDL fails on a lost device | logged — rate-limited per call site, so a broken renderer cannot flood the log — and counted; the game goes on |

- **Draw calls return nothing** to check, apart from `draw_text`, which returns where the text went.
- **`draw_failure_count()`** is the number of draws the renderer refused since startup, plus the render targets that could not be made. A test or a tool compares it before and after a span of draws.
- **"Nothing" is not an error.** An invalid atlas address, a rectangle with no area, a polygon of fewer than three points draw nothing and do not throw.

---

## The draw calls

| Family | Header | Draws | Page |
|---|---|---|---|
| Primitives | `painter/primitives.hh` | points, lines (plain, anti-aliased, thick, dashed, dotted), rectangles, circles, triangles, arrows, crosses | [Shapes and lines](./shapes-and-lines.md) |
| Wide lines | `painter/draw_lines.hh` | lines and polylines of any width, with gradients, ends and corners; filled polygons | [Shapes and lines](./shapes-and-lines.md#wide-lines) |
| Curves | `painter/draw_curves.hh` | points along Béziers, splines, arcs and ellipses, for lines and fills | [Shapes and lines](./shapes-and-lines.md#curves) |
| Triangles | `painter/draw_geometry.hh` | triangles with a colour per corner, plain or textured | [Shapes and lines](./shapes-and-lines.md#triangles) |
| Pictures | `painter/draw_picture.hh` | one picture of an atlas, at a point or fitted into a rectangle | [Pictures and textures](./pictures-and-textures.md) |
| Sprites | `sprite/draw_sprite.hh` | a sprite's frame, or an instance's current frame | [Sprites](../sprites.md) |
| Textures | `painter/draw_texture.hh` | a texture stretched, cropped, flipped, turned, or mapped onto four corners | [Pictures and textures](./pictures-and-textures.md#textures) |
| Meshes | `painter/draw_mesh.hh` | a picture or texture through a grid that effects bend | [Meshes and effects](./meshes-and-effects.md) |
| Text | `text/draw_text.hh` | text from a font, at a point, at a world position or wrapped in a box | [Text](./text.md) |
| Canvases | `canvas/canvas.hh` | a canvas's CPU pixels, shown with `present()` over the target or a rectangle | [The canvas and palettes](./canvas.md) |

---

## What drawing costs

Drawing in neutrino is cheap enough that most games never think about it. When a scene grows large, these are the costs to know:

- **Switching target flushes.** Every push of a layer and every binding of a texture ends SDL's current batch. Push each layer once per frame where you can, rather than in and out per object.
- **Switching texture or blend breaks a batch.** A thousand sprites of one atlas drawn in a row are one GPU call; alternating between two atlases is a call each. Put the pictures a scene draws together in one atlas.
- **A layer is a texture.** Each layer pushed in a frame is cleared and later drawn onto the picture: a fill and a copy of its size. A layer with a size of its own costs in its own pixels.
- **Draw only what shows.** A map ten screens wide drawn whole is ten screens of draws. Cull with [`visible_world_bounds`](./camera.md#culling).
- **Bake what does not change.** Scenery drawn once into an on-demand layer, or into a texture with `compose()`, costs one copy a frame.
- **Checks have a price.** `fill_polygon` checks a non-convex polygon's edges against each other, O(n²) in its corners; a mesh's grid has `(cols + 1) × (rows + 1)` corners, each run through its effects.

---

## Below the painter

`get_renderer()` (`<neutrino/video/device.hh>`) returns the raw renderer, and `texture::native()` a texture's raw handle: the escape hatch for the rare effect the painter cannot draw. Drawing through them bypasses everything the painter adds — the painter state, snapping, the clip, failure counting — and state set on them does not reach the painter's draws, which set what they use at every call. Prefer the painter; if you find something it cannot draw, that is worth reporting.

---

## Next

- [Shapes and lines](./shapes-and-lines.md): every primitive, wide lines, curves, fills and triangles.
- [Layers](./layers.md): order, kept pictures, resolutions and styles.
