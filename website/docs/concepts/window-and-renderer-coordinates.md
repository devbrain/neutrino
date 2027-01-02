---
sidebar_position: 4
title: Window and renderer coordinates
description: Window points, drawable pixels, logical canvases, and how to keep drawing and input aligned.
---

# Window and renderer coordinates

A window can be **800 × 600 points**, contain **1600 × 1200 drawable pixels**, and
show a game drawn on a **640 × 360 logical canvas**. All three sizes can be correct
at the same time.

The window tells the operating system how much space the application occupies.
The drawable tells the renderer how many pixels it can produce. The logical canvas
tells your game which coordinates to use for drawing and interaction.

For ordinary game code, lay out content using `render_size()` and hit-test it using
`input.pointer().render`. Neutrino maps the pointer through the window's presentation
transform for you.

## Three measurements of the same picture

| Measurement | Units | Use it for |
|---|---|---|
| **Window size and position within the window** | Window points | Window dimensions (`application_config::width`, `window_size()`, `set_window_size()`), raw mouse events, APIs that expect window-relative positions. |
| **Drawable size** | Physical output pixels | Understanding HiDPI density and the resolution of the window's rendering surface. |
| **Renderer coordinates** | Drawing units | Shapes, sprites, HUD layout, and hit testing. With logical presentation, these are your design canvas units. |

The default origin is at the top left: **x increases to the right, y increases downward**.
Window coordinates are relative to the client area, excluding the title bar and borders;
they are not desktop coordinates.

```mermaid
flowchart TB
    W["Window points<br/>Mouse at (200, 200)"]
    P["Drawable pixels<br/>(400, 400) at density 2"]
    R["Renderer coordinates<br/>(160, 100) on a 640 × 360 canvas"]
    W -->|"Apply pixel density"| P
    P -->|"Undo letterbox offset and presentation scale"| R
    R -.->|"to_window_coords(): inverse mapping"| W
```

This diagram assumes the raw renderer's view is left as the engine sets it. The full
conversion also follows a view changed through the escape hatch, as explained
[below](#panels-clips-layers-and-the-raw-view).
Camera projection is a further, separate transform: see [coordinate spaces](./coordinate-spaces.md)
for world positions, camera movement, and the strong quantity types.

### Query the size you actually need

```cpp
#include <neutrino/video/device.hh>
#include <neutrino/window.hh>

void inspect_sizes() { // Call from ready() or a scene, with the window as the render target.
    const neutrino::dim window = neutrino::window_size();           // window points
    const neutrino::dim drawable = neutrino::window_pixel_size();   // the drawable's pixels
    const neutrino::dim canvas = neutrino::render_size();           // what scenes draw in
    // Example: window.width == 800, drawable.width == 1600, canvas.width == 640.
}
```

Call these after the application is ready, in `ready()` or scene callbacks; they are not
constructor-time queries. `window_size()` and `window_pixel_size()` return `{0, 0}`, and log
it, when the window system cannot tell. Both ask the window itself, so a bound texture does not
change them; `render_size()` is the one to read with the **window as the render target**.
Without a logical size, the drawable's size is simply `render_size()`.

`render_size()` reports the current logical presentation size if one is enabled. With the
window as the target and no logical presentation, it reports the **window drawable size**.
It is the size of the whole canvas, not of a panel drawn inside it. Offscreen targets
also need special care; see [render textures](#render-textures-add-another-space).

## Choose a canvas policy

### Reflow: a larger drawable gives you more room

Leave `application_config::logical_size` unset. In the default full-window view, one drawing
unit is one drawable pixel, and `render_size()` follows the drawable size.

This is useful for editors, inspectors, and games intended to reveal more content in a larger
window. Your layout decides what to do with the extra room. On a HiDPI display, reflow alone
does not keep a button the same size in window points: density-aware UI layout is a separate
choice.

### Fixed canvas: keep the same layout and fit it to the window

Set a logical size when the game should retain its design coordinates as the window changes:

```cpp
#include <neutrino/application.hh>

neutrino::application_config make_config() {
    neutrino::application_config cfg;
    cfg.title = "Coordinate example";
    cfg.width = 800;                         // Window points.
    cfg.height = 600;
    cfg.high_pixel_density = true;           // Allow a high-density drawable.
    cfg.logical_size = neutrino::dim{640, 360};
    cfg.scale = neutrino::scale_mode::letterbox;
    return cfg;
}
```

`high_pixel_density` requests support for a high-density drawable. It does not guarantee
a particular density; query the actual sizes. Density can change when the window moves
between displays.

| Fit mode | What happens | Typical use |
|---|---|---|
| `letterbox` | Preserve aspect ratio, show the whole canvas, leave bars where necessary. | A game or menu whose whole layout must stay visible. |
| `integer_scale` | Use a whole-number enlargement, preserving aspect ratio. | Pixel art; use nearest-neighbor texture sampling as well when crisp texels matter. |
| `overscan` | Preserve aspect ratio and fill the drawable, cropping canvas edges. | Content with a safe central area and expendable borders. |
| `stretch` | Fill the drawable with independent horizontal and vertical scales. | Content where distortion is acceptable. |

Integer presentation does not shrink below 1×. A drawable smaller than the logical canvas
can therefore crop it. The fit mode controls presentation geometry; it does not choose
texture filtering.

## Worked example: HiDPI and letterboxing

Use the configuration above and suppose the display supplies a density of **2 drawable
pixels per window point** on both axes.

![An 800 by 600 point window contains a 1600 by 1200 pixel drawable. The 640 by 360 logical canvas fills its width, with 75 point letterbox bars above and below. A click at window position 200, 200 maps to render position 160, 100.](../../static/img/concepts/window-renderer-coordinates.svg)

First, fit the logical canvas into the drawable:

```text
drawable size = (800, 600) × 2 = (1600, 1200) pixels
fit scale     = min(1600 / 640, 1200 / 360) = 2.5 pixels per drawing unit
content size  = (640, 360) × 2.5 = (1600, 900) pixels
bar height    = (1200 - 900) / 2 = 150 pixels = 75 window points
```

The top-left of the canvas is at window position `(0, 75)`, not `(0, 0)`.
To map a window position, first convert it to drawable pixels, subtract the content
offset, then divide by the fit scale:

```text
render_x = (window_x × 2 -   0) / 2.5
render_y = (window_y × 2 - 150) / 2.5
```

| Window position (points) | Drawable position (pixels) | Render position (drawing units) | Meaning |
|---|---|---|---|
| `(400, 300)` | `(800, 600)` | `(320, 180)` | Center of the canvas. |
| `(200, 200)` | `(400, 400)` | `(160, 100)` | Inside the canvas. |
| `(0, 75)` | `(0, 150)` | `(0, 0)` | Canvas origin. |
| `(400, 40)` | `(800, 80)` | `(320, -28)` | In the top letterbox bar. |

These numbers explain the transform. In code, use the helpers so SDL handles the actual
density, fit mode, and pixel rounding:

```cpp
#include <neutrino/video/device.hh>

void convert_position() { // With the window presentation from the example.
    const neutrino::window_pos mouse{200.0f, 200.0f};
    const neutrino::render_pos canvas = neutrino::to_render_coords(mouse);
    // canvas == (160, 100)

    const neutrino::window_pos back = neutrino::to_window_coords(canvas);
    // back == (200, 200)
}
```

Both directions use the window renderer's current view. The inverse result is still
window-relative; positioning something on the desktop requires the appropriate additional
window-to-desktop conversion.

## Use case: click a button without clicking through the bars

The [input snapshot](./input.md#pointer-position-two-spaces) already contains the converted
position. Use it directly. `on_screen` indicates mouse focus/availability, including the
neutral input given to covered scenes; it does **not** mean “inside the logical canvas.”

Here is a hit test for a button on the `640 × 360` canvas:

```cpp
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/geometry_types.hh>

bool button_clicked(const neutrino::input_snapshot& input, neutrino::dim canvas) {
    const auto& pointer = input.pointer();
    if (!pointer.on_screen) {
        return false;
    }

    const neutrino::render_pos p = pointer.render; // Already converted.
    if (p.x < 0 || p.y < 0 || p.x >= canvas.width || p.y >= canvas.height) {
        return false; // Outside the canvas, including letterbox bars.
    }

    // The button is drawn at {120, 80, 160, 40} in these same coordinates.
    const bool inside_button =
        p.x >= 120 && p.x < 280 && p.y >= 80 && p.y < 120;
    return inside_button && input.pressed(neutrino::mouse_button::left);
}
```

Pass the canvas size used by your layout. For the worked example,
`button_clicked(input, neutrino::dim{640, 360})` accepts the click at `(160, 100)`.
The snapshot reaches a game through a scene's `fixed_update()` or Simplex's `on_update()`;
an `application` has no update hook of its own. A scene's runs on the fixed tick, so also consider
the [fixed-step edge delivery rules](./input.md#input-across-simulation-substeps); Simplex's runs
once per frame.

For raw mouse events, construct a `window_pos` from the event's window-relative x/y and
call `to_render_coords()` once. Do not feed `pointer().render` back into that conversion.
Raw touch positions are normalized: multiply them by the **window size in points** first,
then convert the resulting window position.

## Panels: clips, layers and the raw view

The painter has no viewport and no renderer scale. A part of the screen is one of these:

- **A clip.** `painter_state::clip` stops drawing outside a rectangle and leaves the
  coordinates as they are, so a clipped panel is laid out and hit-tested in render
  coordinates like everything else. See [the painter state](./drawing/painter.md#the-painter-state).
- **A layer or a texture with its own size.** A scene layer declared with its own `size` is
  drawn in its own pixels and lands where its style's `destination` puts it; a target texture
  is drawn into a rectangle with `draw_texture()`. Either way the panel has its own origin and
  scale, and a pointer position maps into it as in
  [render textures](#render-textures-add-another-space) below. For a world drawn into a layer
  through a camera, the scene's `world_under(layer, p, camera)` gives the world point under `p`
  in one call: it undoes the layer's style as the default compositor draws it, then the camera, and gives nothing where `p` is off
  the layer.
- **A camera.** A world drawn at `world_pos` goes through the scene's camera; see
  [coordinate spaces](./coordinate-spaces.md#5-world-to-render-space-the-camera).

The raw renderer behind `get_renderer()` still has SDL's viewport and scale. They are an escape
hatch: the painter does not set them, and they change what `to_render_coords()` returns, since
it follows the window's current view. `input.pointer().render` is calculated **when the
snapshot is captured**, so a view changed later does not move that stored position. Put any
such change back after drawing, so the next frame's input sampling uses the intended view.

## Render textures add another space

A target `texture` has its own dimensions. Binding one directs drawing into that texture,
in its own pixels: (0, 0) is its top-left. Later, `draw_texture(tex, destination)` places the
result in the window's render space. A scene layer is the same: its own pixels inside, placed
by its style when the layers are combined.

```mermaid
flowchart TB
    T["Minimap texture: 256 × 256 pixels<br/>Point (64, 64)"]
    R["Window render space<br/>Point (512, 48)"]
    W["Window points<br/>After presentation and density"]
    T -->|"draw_texture into rectangle (480, 16, 128, 128)"| R
    R -->|"to_window_coords()"| W
    W -.->|"to_render_coords()"| R
    R -.->|"Undo the destination rectangle transform"| T
```

For a full-texture, axis-aligned draw without rotation or flipping:

```text
texture_x = (render_x - destination_x) × texture_width  / destination_width
texture_y = (render_y - destination_y) × texture_height / destination_height

texture_x = (512 - 480) × 256 / 128 = 64
texture_y = ( 48 -  16) × 256 / 128 = 64
```

First reject points outside the destination rectangle. This is useful for selecting a
location on a minimap, painting into an image preview, or interacting with a game view
embedded in an editor.

A scene layer whose world is drawn through a camera needs none of this arithmetic:
`world_under()` undoes the layer's style as the default compositor draws it (its source, destination,
flip, scale, rotation, pivot and offset), then the camera with the layer's own size:

```cpp
// A 160 × 180 view of the world, stretched onto the right half of a 640 × 360 screen.
neutrino::layer_id m_right_view = declare_layer(
    {.size = neutrino::dim{160, 180}, .style = {.destination = neutrino::render_rect{320, 0, 320, 360}}});

void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
    if (in.pointer().on_screen && in.pressed(neutrino::mouse_button::left)) {
        if (const auto picked = world_under(m_right_view, in.pointer().render, m_right_camera)) {
            select_at(*picked);                  // the world point under the pointer
        }                                        // nullopt: the click was off the view
    }
}
```

On a layer drawn as it is, `world_under()` gives what `to_world_coords(p, camera)` gives. Mesh
effects are not undone.

:::important[Window conversion does not pick a point inside a texture]

`to_render_coords()` and `to_window_coords()` use the **window's view**, even while a
texture is the active render target. Binding the minimap does not make these helpers
undo its destination rectangle. Apply that extra mapping yourself.

For texture dimensions, use `texture::size()`. `render_size()` describes the window's
render space; it is not a texture-size query.

`window_pixel_size()` asks the window, not the renderer, so it reports the drawable even while a
texture is bound. For a texture's own layout use `texture::size()`.
:::

See the [render texture tutorial](../tutorial/drawing/04-render-textures.md) for creation,
composition, and drawing.

### Simplex's screen

Starting a Simplex program with `SIMPLEX_MAIN(demo, 320, 200, "Demo", 3.0f)` creates a
**320 × 200 screen**, which is also the logical size, and requests an initial **960 × 600 point
window**. The final drawable pixel count depends on the display. Presentation uses integer
scaling.

The screen is a CPU canvas ([Simplex: the screen](./simplex.md#the-screen)). Each frame Simplex
shows it over the whole render area with the canvas's `present()`; no texture is bound, so the window's
view is the only one, and `on_update(dt, input)` receives `pointer().render` in the screen's
pixels. Resizing the window changes how the screen is presented; it does not change its
dimensions. Ordinary Simplex input needs no additional mapping.

## Use case: respond to resizing

In a scene, `on_resize(dim)` receives the **render-space size**, not the window size.
The application hook `resize_scene(dim)` forwards changes to the active scene and the pinned scene by default.
A custom application can query its initial `render_size()` in `ready()` and override
`resize_scene()` to update its own layout; call the base hook if scene delivery is also needed.

With reflow, a changed drawable usually means a changed layout size. With a fixed logical
canvas, a window resize can change the bars and presentation scale while leaving
`render_size()` unchanged. Neutrino deduplicates these size notifications, so do not expect
a render-space resize callback for every window resize. Scenes receive an initial size
when activated.

If a feature depends on window points or physical pixels, handle the relevant window events
and query those dimensions explicitly. Avoid caching a density or bar offset indefinitely:
the mapping can change after resizing, entering fullscreen, or moving between monitors.

The game can cause these changes itself: `toggle_fullscreen()` and `set_window_size()` resize
the window, and the scenes hear about it through `on_resize` as they do for a resize the player
makes. See [the window and the mouse pointer](./window-and-pointer.md).

## Which space should I use?

| Task | Start with | Additional work |
|---|---|---|
| Place a HUD button | `render_size()` | Lay out and hit-test in the same render coordinates. |
| Aim at the cursor or drag a handle | `input.pointer().render` | Check availability and content bounds. |
| Select a world object | Render-space pointer | `to_world_coords(pointer, camera)`: the world point under it. For a world drawn into a layer with its own size or destination, `world_under(layer, pointer, camera)`. |
| Pick a minimap location | Render-space pointer | Undo the minimap destination transform, then its map projection; for a minimap drawn into a layer through a camera, `world_under()` does both. |
| Interact with a panel drawn into a layer or texture | Render-space pointer | Undo the panel's destination rectangle, then test its bounds. |
| Anchor a window-relative UI element to a drawn point | `to_window_coords(render_pos)` | Supply the window points to the receiving API. |
| Know the window's own size | `window_size()` | Window points; change it with `set_window_size()`. |
| Inspect output resolution | `window_pixel_size()` | Compare with `window_size()` to understand density. |

Keep positions as floats while converting and hit testing. Round only when the receiving
operation requires integer coordinates. Treat positions outside the canvas as meaningful
results to accept or reject deliberately, rather than clamping every pointer into the game.
