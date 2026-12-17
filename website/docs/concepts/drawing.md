---
sidebar_position: 6
title: Drawing
description: Colours, immediate-mode primitives, depth-sorted batches, coarse ordering bands, look-at cameras, and offscreen render textures.
---

# Drawing

Rendering in a 2D engine is often caught between two extremes:
- **Pure immediate mode** makes drawing lines, debug hitboxes, and UI trivially easy, but struggles with 2.5D actor sorting, camera transformations, and batching.
- **Pure retained scene graphs** solve hierarchical transforms and sorting, but introduce heavy heap allocations, synchronization boilerplate, and friction for simple one-off draws.

Neutrino resolves this tension by providing **two distinct, complementary rendering paths** built on top of a unified geometry and camera model:

1. **Immediate Primitives ([`painter.hh`](pathname:///api/)):** Unbuffered, direct submissions to the GPU renderer in call order. Ideal for debug shapes, HUD frames, progress bars, and overlays.
2. **Depth-Sorted Batches ([`sprite_batch`](pathname:///api/)):** A lightweight draw sink that decouples *when* entities decide to draw from *how* they are projected, depth-sorted, and painter-ordered.

Alongside these paths, **Look-at Cameras ([`camera`](pathname:///api/))** provide mathematically exact, drift-free parallax projection, while **Textures ([`texture`](pathname:///api/))** let you bake complex or static scenes to VRAM once and draw them cheaply, or stream CPU-generated pixels every frame. Underneath, a scene can declare **layers** that a **compositor** combines (part 6), and the **painter state** can be saved and restored (part 7).

```mermaid
flowchart TD
    subgraph Input ["Gameplay & Scene State"]
        Actors["World Actors<br/><i>(Player, Enemies, Projectiles)</i>"]
        Debug["Physics & Hitboxes<br/><i>(Colliders, Velocities)</i>"]
        HUD["Screen UI & HUD<br/><i>(Health Bar, Minimap)</i>"]
        StaticMap["Map Geometry<br/><i>(Tilesets, Backdrops)</i>"]
    end

    subgraph Pipeline ["Drawing Subsystems"]
        Cam["camera & to_screen()<br/><i>(Look-at, zoom, parallax)</i>"]
        RT["texture::compose()<br/><i>(Bake static layers to VRAM)</i>"]
        Batch["sprite_batch<br/><i>(Sort by layer, depth, call order)</i>"]
        Imm["draw_* immediate primitives<br/><i>(Direct call-order submission)</i>"]
    end

    subgraph Presentation ["Global Renderer / Target Canvas"]
        Target["neutrino::renderer (640x360 Render Space)"]
    end

    StaticMap -->|"Bake once"| RT
    RT -->|"draw_texture()"| Target
    Actors -->|"batch.add(pos, layer, depth)"| Batch
    Cam -.->|"Projects world coords"| Batch
    Batch -->|"batch.flush()"| Target
    Debug -->|"draw_line(), draw_rect()"| Imm
    HUD -->|"draw_sprite(), draw_rect_fill()"| Imm
    Imm --> Target
```

---

## Vocabulary at a glance

| Type | Header | Role | Lifetime & Responsibility |
|---|---|---|---|
| [`color`, `fcolor`, `colors`](pathname:///api/) | `<neutrino/video/color.hh>` | Colour values | `color` is 8-bit RGBA, `fcolor` float RGBA; `colors::` is the named X11 palette. Plain values, freely copied.
| [`draw_*`](pathname:///api/) | `<neutrino/video/painter.hh>` | Immediate-mode primitives, textures and atlas pictures (`draw_sprite` comes with `<neutrino/video/sprite.hh>`) | Free functions submitting directly to `get_renderer()` in call order. |
| [`sprite_draw_params`](pathname:///api/) | `<neutrino/video/sprite/draw_sprite.hh>` | Draw transform | Value struct: `.scale`, `.flip`, and `.rotation_degrees`. |
| [`draw_picture`, `quad_params`, `fit`](pathname:///api/) | `<neutrino/video/painter/draw_picture.hh>` | An atlas picture | Draws one picture of an uploaded atlas, by its `atlas_address`, at a point or fitted into a rectangle; `quad_params` holds the pivot it is held by, scale, flip, rotation, tint and crop. |
| [`line_params`, `draw_polyline`, `fill_polygon`, `draw_geometry`](pathname:///api/) | `<neutrino/video/painter/draw_lines.hh>`, `draw_geometry.hh` | Lines, fills and triangles | Wide lines with gradients, ends and corners; simple polygons filled; triangles with a colour at each corner, textured or not. Each call is one draw. |
| [`draw_mesh`, `mesh_params`, `mesh_grid`, `per_corner`](pathname:///api/) | `<neutrino/video/painter/draw_mesh.hh>`, `mesh_effects.hh` | Meshes and effects | A picture or a texture drawn through a grid whose corners effects move, recolour or point elsewhere; the built-in effects are values the scene owns. Each call is one draw. |
| [`cubic_bezier`, `catmull_rom`, `arc`, `ellipse`](pathname:///api/) | `<neutrino/video/painter/draw_curves.hh>` | Curves | Functions returning points, within a tolerance, to draw with `draw_polyline` or fill with `fill_polygon`. |
| [`draw_layer`](pathname:///api/) | `<neutrino/video/world/sprite_batch.hh>` | Coarse ordering band | Strongly-typed integer wrapper sorting categories before continuous depth. |
| [`sprite_batch`](pathname:///api/) | `<neutrino/video/world/sprite_batch.hh>` | Depth-sorted draw sink | Collects sprite visuals and states, sorts back-to-front, projects through a camera, and flushes. |
| [`camera`](pathname:///api/) | `<neutrino/video/world/camera.hh>` | 2D look-at camera | Defines viewport center (`target`), `zoom`, and parallax origin (`parallax_rest`). |
| [`texture`](pathname:///api/) | `<neutrino/video/texture.hh>` | GPU image | One type, three access modes (`fixed`, `streaming`, `target`). Draw it with `draw_texture()`; bake target textures once with `compose()`, or draw into one with `WITH_TARGET`. |
| [`render_layer`](pathname:///api/) | `<neutrino/video/world/render_layer.hh>` | Compositor slot | Game-owned layer slotted between static tile map layers in a `world_compositor`. |
| [`layer_id`, `push_layer`, `scoped_layer`, `WITH_LAYER`, `layer_style`](pathname:///api/) | `<neutrino/video/painter/layer_ops.hh>` | A scene's layers | Declared with `declare_layer` in the scene's constructor; pushed and popped during its `render()`; styled live with `style_of(id)`. Not to be confused with `draw_layer`, a `sprite_batch` sort band. |
| [`composition`, `compositor`](pathname:///api/) | `<neutrino/video/painter/composition.hh>` | Combining the layers | What a scene's compositor receives after `render()`; `default_compositor` draws the layers in declaration order. |
| [`painter_state`, `scoped_state`, `WITH_STATE`](pathname:///api/) | `<neutrino/video/painter/painter_state.hh>` | Colour, blend, line style, clip | Each scene's own; saved and restored around helpers; every push popped before the call into the scene returns. |

---

## 1. Colors (`<neutrino/video/color.hh>`)

Every draw call takes a colour. Neutrino has two colour types and one palette:

| Name | Channels | Use it for |
|---|---|---|
| `neutrino::color` | `std::uint8_t r, g, b, a` (0–255) | Everything the draw API takes. Default-constructed it is opaque black. |
| `neutrino::fcolor` | `float r, g, b, a` (0–1) | Colour maths that wants continuous values: easing, gamma, physically based mixing. |
| `neutrino::colors::*` | named `color` constants | `colors::white`, `colors::forest_green`, `colors::transparent`, ... `colors::f::*` holds a small `fcolor` subset. |

```cpp
#include <neutrino/video/color.hh>

const neutrino::color hp_bar{220, 40, 40};            // alpha defaults to 255
const neutrino::color glass{180, 220, 255, 96};       // translucent
const neutrino::color sky = neutrino::colors::sky_blue;
```

:::caution[The palette uses X11 values, not CSS]

The names follow the X11 colour list, and so do the values. A few common names differ from CSS/HTML:

| Name | Neutrino (X11) | CSS |
|---|---|---|
| `colors::gray` / `grey` | 190, 190, 190 | 128, 128, 128 |
| `colors::dark_gray` | 169, 169, 169 (lighter than CSS gray) | 169, 169, 169 |
| `colors::green` | 0, 255, 0 | 0, 128, 0 (CSS `lime` is 0, 255, 0) |

If you need an exact value, write it out: `neutrino::color{128, 128, 128}`.
:::

### Operations

All of these are `constexpr`, so they work in constant expressions too.

| Operation | Result | Notes |
|---|---|---|
| `a.mix(b, t)` / `neutrino::lerp(a, b, t)` | linear blend, `t` in [0, 1] | All four channels, alpha included. 8-bit results truncate: `black.mix(white, 0.5f)` is 127. |
| `c.premultiply()` | rgb × alpha, alpha kept | What straight-alpha `c` looks like over black; the input to premultiplied blending. |
| `c.luminance()` | perceived brightness | BT.709 weights (0.2126 R + 0.7152 G + 0.0722 B), in the channel's range. |
| `c.to_grayscale()` | luminance in r, g and b | Alpha kept. |
| `a + b` | channel-wise sum, saturating | Alpha is added too, so opaque + anything stays opaque. Light mixing: `red + green` is yellow. |
| `c * f` | rgb × `f`, clamped | Brightness; alpha untouched. `c * 0.5f` darkens, `c * 1.5f` brightens. Only `color * float` is defined, not `float * color`. |
| `c.adjust_brightness(f)` | same as `c * f` | The named form. |
| `neutrino::alpha_blend(src, dst)` | `src` composited over `dst` | Straight alpha, on the CPU; the GPU does this for you when the blend mode is `blend`. |

```cpp
using namespace neutrino;

const color fade   = lerp(colors::black, colors::orange, intro_t);   // fade in from black
const color shadow = colors::black.mix(colors::navy_blue, 0.3f);     // tinted shadow
const color hover  = button_color * 1.2f;                            // highlight
const color warmth = base + color{20, 8, 0, 0};                      // add, don't overflow
const bool  light  = background.luminance() > 128;                   // pick dark or light text
```

### `color` and `fcolor`

Conversion is explicit in both directions, so a float colour never sneaks into the 8-bit API:

```cpp
const neutrino::fcolor f{neutrino::colors::coral};    // 0..255 -> 0..1
const neutrino::color  c{f};                          // 0..1 -> 0..255, clamped, truncated
```

Float-to-byte conversion clamps to [0, 1] and **truncates**, so `fcolor` 0.5 becomes 127, not 128. A `color` → `fcolor` → `color` round trip is exact. The idiom is: do the maths in `fcolor`, convert once at the draw call.

### Packing pixels

`neutrino::to_rgba32(c)` packs a colour as `0xRRGGBBAA` and `neutrino::from_rgba32()` unpacks it. That is exactly the pixel layout of an RGBA8888 [streaming texture](#streaming-textures), the default format of `texture::create()`:

```cpp
auto px = canvas.lock();
px.row(y)[x] = neutrino::to_rgba32(neutrino::colors::gold);
```

### Alpha and the blend mode

Every draw blends with the painter's blend mode, which starts as `blend_mode::blend`, so a colour's alpha shows:

```cpp
neutrino::draw_rect_fill(neutrino::rect{0, 0, 640, 360}, neutrino::color{0, 0, 0, 128});   // dim the screen
```

`set_draw_blend_mode()` picks another operation — `none` (colour and alpha written as they are), `add`, `mul` or `mod` — for every draw that follows, sprites and textures included: a texture keeps no blend of its own. `draw_line_aa` blends its edge pixels itself.

See [Drawing tutorial, Part 5: Colors](../tutorial/drawing/05-colors.md) for a runnable demo of every operation.

---

## 2. Immediate-Mode Primitives (`<neutrino/video/painter.hh>`)

When you want to draw a health bar, highlight a selected tile, or visualize a physics collider, you do not want to construct a scene node. You want to call a function.

Neutrino provides immediate-mode free functions for points, lines, rectangles, circles, arrows, and crosses:

```cpp
#include <neutrino/video/painter.hh>
#include <neutrino/video/color.hh>

// Draw filled and outlined geometry in render-space coordinates
neutrino::draw_rect_fill(neutrino::rect{10, 10, 120, 20}, neutrino::colors::dark_gray);
neutrino::draw_rect_fill(neutrino::rect{12, 12, 80, 16},  neutrino::colors::forest_green);
neutrino::draw_rect(neutrino::rect{10, 10, 120, 20},      neutrino::colors::white);

// Specialized line styles for debugging vectors and paths
neutrino::draw_line(neutrino::point{0, 0}, neutrino::point{100, 100}, neutrino::colors::red);
neutrino::draw_line_aa(neutrino::point{0, 10}, neutrino::point{100, 110}, neutrino::colors::yellow);
neutrino::draw_line_thick(neutrino::point{0, 20}, neutrino::point{100, 120}, 3.0f, neutrino::colors::cyan);
neutrino::draw_line_dashed(neutrino::point{0, 30}, neutrino::point{100, 130}, 8, 4, neutrino::colors::magenta);
neutrino::draw_line_dotted(neutrino::point{0, 40}, neutrino::point{100, 140}, 6, neutrino::colors::white);

// Directional vectors and markers
neutrino::draw_arrow(neutrino::point{50, 50}, neutrino::point{80, 20}, 8, 30.0f, 1.5f, neutrino::colors::orange);
neutrino::draw_cross(neutrino::point{50, 50}, 4, 1.0f, neutrino::colors::white);
```

### Float coordinates & pixel snapping

SDL3 draws in floats, and so does Neutrino: every primitive is implemented once on float render-space coordinates, and the integer `point` / `rect` overloads above forward to it. Use `render_pos` and `render_rect` to draw at fractional positions, which under a scaled presentation (say, a 640×360 logical canvas in a 1920×1080 window) land on distinct physical pixels for smooth sub-pixel motion:

```cpp
neutrino::draw_rect_fill(neutrino::render_rect{x, y, 24.0f, 4.0f}, neutrino::colors::red);
neutrino::draw_sprite(neutrino::render_pos{m_player_x, m_player_y}, m_player.state());
```

Spell the float types out. A braced `{x, y}` deliberately keeps selecting the integer overload, so existing calls such as `draw_point({1, 2})` stay unambiguous.

Integer-scaled pixel art usually wants every edge on a whole logical pixel instead: a sprite at a fractional position with nearest-neighbour sampling otherwise shows uneven pixel widths ("pixel crawl") while it moves slowly. Opt in with the `pixel_snap` policy:

```cpp
neutrino::application_config cfg;
cfg.logical_size = neutrino::dim{320, 200};
cfg.scale = neutrino::scale_mode::integer_scale;
cfg.snap = neutrino::pixel_snap::logical;   // round positions, edges and sprite extents
```

`pixel_snap::off` (the default) passes fractions through untouched; `neutrino::set_pixel_snap()` changes the policy at runtime. Circles are the one exception: the circle rasterizer is integer-only, so `draw_circle` and `draw_circle_fill` always round their centre and radius.

### Color scoping & error reporting

Drawing is fire-and-forget: draw and set functions in `painter.hh` return `void`, so there is nothing to check at the call site.

- **Invalid arguments throw.** A non-finite or non-positive sprite scale, or a non-finite rotation, is a bug in the calling code and fails loudly.
- **SDL failures are logged and counted.** If SDL rejects a draw (e.g. an invalidated graphics context), the engine logs SDL's error, rate-limited per call site so a broken renderer cannot flood the log, and increments `neutrino::draw_failure_count()`. Tests and tools can compare the count before and after a span of draws.
- **Getters return values directly.** `get_draw_color()`, `get_draw_blend_mode()` and `get_line_style()` read the current scene's painter state.
- **Drawing needs a scene.** Draws and the painter state functions work during the calls the engine makes into a scene — `on_enter`, updates, events, `render()` — and fail outside them, in `ready()` or a scene's constructor. Bake render textures in `on_enter` or later.

Calls that take a trailing `neutrino::color` use that color for the single call; **the draw color set before is unchanged**:

```cpp
// 1. Sets the scene's draw color for subsequent color-less calls:
neutrino::set_draw_color(neutrino::colors::red);
neutrino::draw_point(10, 10);
neutrino::draw_point(11, 10);

// 2. Trailing color overload: draws green; the draw color stays red:
neutrino::draw_line(0, 0, 50, 50, neutrino::colors::green);

// Still draws red!
neutrino::draw_point(12, 10);
```

### Immediate sprite drawing

You can also draw sprites immediately without a batch:

```cpp
neutrino::sprite_draw_params params{
    .scale = 2.0f,
    .flip = neutrino::sprite_flip::horizontal,
    .rotation_degrees = 45.0f,
};

// Draw a registered visual reference at an anchor point
neutrino::draw_sprite(neutrino::point{100, 150}, player_visual, params);

// Or draw an animated runtime state (advances automatically with the frame loop)
neutrino::draw_sprite(neutrino::point{200, 150}, player_instance.state(), params);
```

:::tip[Pixel-perfect tile stretching]
When rendering tile grids under fractional camera zoom, rounding position and size independently causes 1-pixel seams between neighboring tiles.

For this specific use case, `sprite/draw_sprite.hh` provides an explicit destination rectangle overload:
```cpp
neutrino::draw_sprite(neutrino::rect{x, y, w, h}, tile_visual, neutrino::sprite_flip::none);
```
Here, the caller derives `rect` from two projected world corners, guaranteeing that adjacent tiles share exact integer boundaries on screen.
:::

### Atlas pictures

A **picture** is one entry of an uploaded atlas, named by its `atlas_address`. `draw_picture()` puts it on screen without a sprite sheet, either at a point or fitted into a rectangle.

An uploaded atlas is a `neutrino::atlas` (`<neutrino/video/atlas/atlas.hh>`). It is an owner, as a `font` is: move-only, and released when it goes. `address(i)` names its pictures. Keep it as a member of the scene that draws it.

One image becomes an atlas of one picture in one call. `load_picture()` (`<neutrino/video/atlas/picture_loader.hh>`) decodes it, packs it into an atlas of its own and uploads it:

```cpp
neutrino::atlas m_logo = neutrino::load_picture(bytes);   // or a file path; its picture is address(0)
```

- The picture is filtered linearly when drawn at another size, like every atlas. Pass `texture_filter::nearest` for pixel art: `load_picture(bytes, atlas_texture_format::automatic, texture_filter::nearest)`.
- Each call uploads a new atlas; nothing is cached by path.
- An image that cannot be read or decoded throws.
- A temporary atlas gives no address: `load_picture(bytes).address(0)` does not compile, as the atlas would be gone at the end of the line.

Several pictures share one atlas when you build it yourself: an `image_bank` of pictures, `build_atlas` packs them into pages on the CPU, and `atlas::create` uploads them. Each picture carries a **pivot**, the point it is held by when drawn; it is the top-left unless given. `slice_grid` and `slice_image` (`<neutrino/video/image/image_slicer.hh>`) cut a sheet image into a bank:

```cpp
const neutrino::image sheet = neutrino::load_image(bytes);
neutrino::atlas m_hero = neutrino::atlas::create(
    neutrino::build_atlas(neutrino::slice_grid(sheet, {.cell = {16, 24}}, neutrino::anchor::bottom_centre)));
// m_hero.address(i) is cell i, row by row; each is held by the middle of its bottom edge.
```

`slice_grid` also takes a `margin` round the sheet, a `spacing` between cells and a `count`, as Tiled describes a tileset. A parser of a multi-picture file fills a bank with `image_bank_builder`, giving each picture its id and pivot in `add(picture, id, pivot)`. `get_picture_properties(address)` gives a picture's `rect` (`{0, 0, w, h}`) and its `pivot` in its own pixels.

Drawing it:

```cpp
// At a point: the picture's pivot at (x, y); for load_picture's, its top-left.
neutrino::draw_picture(neutrino::point{x, y}, m_logo.address(0));

// Held by its centre instead: centred on (x, y), and it zooms and turns about its centre.
neutrino::draw_picture(neutrino::point{x, y}, m_logo.address(0),
                       {.pivot = neutrino::anchor::centre, .scale = 2.0f, .rotation_degrees = 30.0f,
                        .tint = neutrino::colors::red});

// Fitted into a rectangle: stretch (the default), aspect (proportions kept, centred) or
// centre (its own size, centred; it may overflow a smaller rectangle).
neutrino::draw_picture(neutrino::rect{0, 0, 320, 200}, m_logo.address(0), neutrino::fit_mode::aspect);
```

`quad_params` holds `pivot`, `scale`, `flip`, `rotation_degrees`, `tint` and `crop`:

- **pivot** is the point of the picture it is held by. At a point it lands on the point; in a rectangle it is wherever the fit puts it. Scale and rotation work about it. Give it as a fraction of the picture (`anchor::centre`, `anchor::bottom_centre`, `anchor::fraction(0.5f, 0.25f)`) or in the picture's own pixels (`anchor::pixel(12, 31)`, say a character's feet). It may lie outside the picture, which then orbits it. Unset, it is the picture's own pivot.
- **scale** grows or shrinks the picture about the pivot; in a rectangle it multiplies the fitted size.
- **rotation_degrees** turns clockwise about the pivot. 0 draws exactly as no rotation.
- **flip** mirrors the picture, and the pivot moves with it as a point of the picture. At a point, a picture held by its top-left and flipped horizontally lies to the *left* of the point; in a rectangle it stays in its box. `flip_mode::diagonal` swaps the axes, as Tiled does.
- **tint** multiplies colour and alpha for this call only.
- **crop** is an `insets` — pixels taken off the picture's own edges: `{.left = 4}` cuts its four leftmost columns. What remains stays where it would have been drawn, so a picture sliding into view is a crop plus the inset added to the point.

An invalid address (`atlas_address{atlas_id{}, 0}`) means "no picture" and draws nothing. An address into an atlas that went, or a picture index out of range, throws at the call.

### Wide lines (`<neutrino/video/painter/draw_lines.hh>`)

The one-pixel `draw_line` and `draw_rect` above have a second form that takes a `line_params`: how wide the line is, its colours across and along it, and its ends and corners. It is passed with each call, as `quad_params` is to `draw_picture`.

```cpp
struct line_params {
    float              width{1.0f};
    std::vector<color> width_gradient;   // from the left edge to the right, spread evenly
    std::vector<color> length_gradient;  // from the first pixel to the last, spread evenly
    line_end           ends{line_end::flat};          // flat, extended, round
    line_corner        corners{line_corner::sharp};   // sharp, cut, round
    float              cut_angle{29.0f};  // degrees: a sharp corner narrower than this is cut
};

void draw_line(const point& a, const point& b, const line_params& p);
void draw_polyline(std::span<const point> points, const line_params& p, closed shape = closed::no);
void draw_rect(const rect& r, const line_params& p);
// draw_line and draw_polyline also take render_pos points.
```

```cpp
neutrino::line_params beam;
beam.width = 5.0f;
beam.width_gradient = {neutrino::color{255, 0, 0, 0}, neutrino::colors::red, neutrino::color{255, 0, 0, 0}};
beam.ends = neutrino::line_end::round;
neutrino::draw_line(neutrino::point{20, 40}, neutrino::point{300, 40}, beam);
```

- **Points name pixels**, as in the one-pixel `draw_line`: the centre line runs through pixel centres, (x + 0.5, y + 0.5). Odd widths are crisp: a line of width 5 along row y covers rows y − 2 … y + 2. A `render_pos` point is a pixel too, at a fraction.
- **Colours.** Each gradient is colours spread evenly and interpolated between them; one colour is a solid line. `width_gradient` runs from the left edge to the right, as seen walking from the first point to the last; `length_gradient` runs over the whole length, and round a closed polyline back to its start. A colour given more than once holds over more of the line: `{red, red, red, clear}` fades only in the last third. Given both, they multiply per channel, so an alpha profile across and a colour ramp along make a glowing beam. Given neither, the line is in the draw colour.
- **Ends** of an open polyline and of every dash: `flat` at the end pixels' outer edges; `extended`, square, half the width past the end points; `round`, a half disc. **Corners**: `sharp`, `cut` or `round`; a sharp corner narrower than `cut_angle` is cut, so narrow angles make no long spikes.
- **Blended once.** The pieces of a line never overlap at its corners, so a translucent line is as translucent everywhere, except where it crosses itself.
- **The line style applies.** Under `set_line_style(line_style::dashed(...))` the polyline is cut into dashes counted along its whole length and across its corners, each dash with the line's ends; dotted, it is dots as wide as the line.
- `draw_rect(r, p)` draws along the border pixels `draw_rect(r)` draws, closed and clockwise, so its `width_gradient` runs from the outside in and a wider line grows to both sides: width 3 covers the borders of `r` grown by one, `r`, and `r` shrunk by one.
- **One call, one draw**: all its triangles, dashes included, reach the renderer together.
- A width that is not positive and finite, a `cut_angle` outside 0–180, or a point that is not finite throws.

### Curves (`<neutrino/video/painter/draw_curves.hh>`)

Curves are functions that return points; they draw nothing and need no scene. Draw the points with `draw_polyline`, or fill them with `fill_polygon`.

| Function | The curve |
|---|---|
| `quadratic_bezier(p0, c, p1)` | from `p0` to `p1`, pulled towards `c` |
| `cubic_bezier(p0, c0, c1, p1)` | from `p0` to `p1`, leaving towards `c0` and arriving from `c1` |
| `catmull_rom(through, closed)` | a smooth curve through every point; centripetal, so close points make no loops |
| `arc(centre, radius, from_degrees, to_degrees)` | part of a circle, clockwise when `to_degrees` is the larger |
| `ellipse(centre, rx, ry)` | closed, from its rightmost point clockwise; its first point not repeated |

```cpp
const auto beam = neutrino::cubic_bezier(start, pull_a, pull_b, end);
neutrino::draw_polyline(beam, glow);                                    // the curve as a wide line
neutrino::fill_polygon(neutrino::ellipse(neutrino::render_pos{160, 90}, 30, 12), neutrino::colors::gold);
```

- Each takes a last `tolerance` argument, `curve_tolerance` (0.25 px) by default: the furthest the straight pieces between the points stray from the true curve. A larger tolerance gives fewer points.
- The points are in the space of the points given, so a curve through pixels draws through those pixels.
- Angles are degrees clockwise from +x on screen, as rotations are.
- An ellipse is always a simple polygon, so it never fails `fill_polygon`. One too thin to keep three points (a radius of zero, say, at the end of a squash animation) comes back as its long axis: two points, which fill nothing and outline a line.

### Filled polygons (`fill_polygon`)

```cpp
void fill_polygon(std::span<const render_pos> points);                 // in the draw colour
void fill_polygon(std::span<const render_pos> points, const color& c);
// and the same two with whole-pixel point corners
```

- **Positions, not pixels.** A fill is continuous, like `draw_rect_fill`: the pixels whose centres lie inside are drawn, so a rectangle's four corners fill what `draw_rect_fill` fills. Lines run through pixel centres, so a disc filled round a line's point (x, y) is centred on (x + 0.5, y + 0.5).
- **Any simple polygon**, of either winding. A convex one is cut into a fan of triangles, any other by ear clipping; either way the triangles meet edge to edge, so the fill is blended once.
- A polygon that is not simple throws: an edge that crosses or touches another. Split such a shape into two calls. The edges are checked at every call, O(n²) in the corners; convex polygons skip the check.
- Fewer than three points, or all on one line, draw nothing. Points closer than a thousandth of a pixel count once.
- Under `pixel_snap::logical` the polygon is checked and cut as given, and only the corners of its triangles are rounded.

### Triangles (`<neutrino/video/painter/draw_geometry.hh>`)

Under all of these is `draw_geometry`: triangles with a colour at each corner, interpolated across, untextured or showing an atlas picture or a texture.

```cpp
const std::array<neutrino::vertex, 3> tri{{
    {.position = {100, 20}, .color = neutrino::colors::red},
    {.position = {160, 120}, .color = neutrino::colors::green},
    {.position = {40, 120}, .color = neutrino::colors::blue},
}};
neutrino::draw_geometry(tri);
```

- A `vertex` is a `render_pos`, a colour and a `uv_pos` (0–1 across the picture or texture). Positions are continuous, as for fills.
- The vertices are taken in threes, or by `indices`, three to a triangle. Textured, the colour multiplies the texture; `uv_wrap::repeat` tiles it.

### Meshes (`<neutrino/video/painter/draw_mesh.hh>`)

`draw_mesh` lays a grid of vertices over a rectangle, calls effects with the whole grid, and draws its cells through `draw_geometry`: a waving flag, a card turning in 3-D, a lens. The source is an atlas picture or a texture (a layer's, a canvas, one made with `compose()`), or a part of it.

```cpp
neutrino::wave_horizontal m_wave{.amplitude = 3, .frequency = 1.5f, .speed = 1};
neutrino::rotate_3d m_turn{.yaw_speed = 90, .shade = 0.5f};

void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot&) override {
    m_wave.advance(dt);
    m_turn.advance(dt);
}
void render() override {
    neutrino::draw_mesh(flag_rect, m_flag, {m_wave}, {.grid = {2, 24}});
    neutrino::draw_mesh(card_rect, m_card, {m_turn});
    neutrino::draw_mesh(lens_rect, m_map, {neutrino::per_corner([](neutrino::uv_pos place, neutrino::vertex& c) {
        /* point c.uv nearer the middle */
    })});
}
```

- **`mesh_params`:** `grid`, the cells across and down (9 × 9 by default, 1–256 each way); `tint`, every corner's starting colour; `source`, the part shown, in the source's own pixels; `wrap`, a texture's `uv_wrap`. With no effects the call is one copy, as `draw_texture` draws it.
- **An effect** is anything callable with a `mesh_grid&` (`mesh_effect`): an object with `operator()`, a plain function, a lambda. Effects run in the order given. The grid has `(cols + 1) × (rows + 1)` corners: `at(col, row)`, `corners()` row by row, `place(col, row)` (0–1 across and down, fixed), and `bounds()`, the box of the shape as it is now. `per_corner(rule)` makes an effect of a rule for one corner.
- **The built-in effects** (`<neutrino/video/painter/mesh_effects.hh>`) are values with named fields, in render pixels and degrees:

  | Effect | Fields | What it does |
  |---|---|---|
  | `wave_horizontal`, `wave_vertical` | `amplitude`, `frequency` (waves over the grid), `phase` (in waves), `speed` | move rows sideways, or columns up and down, along a sine; `advance(dt)` moves the phase |
  | `skew_horizontal`, `skew_vertical` | `angle` (−90..90) | slant the shape about its middle, its edges turning clockwise for a positive angle |
  | `perspective` | `top`, `bottom` | narrow the rows from top to bottom, each about its own middle |
  | `pinch_punch` | `centre`, `radius`, `amount` | bulge out (above 0) or pinch in (below 0) round the centre |
  | `rotate_3d` | `pitch`, `yaw`, `roll`, their `*_speed`, `pivot`, `perspective`, `shade` | turn in 3-D (roll, then yaw, then pitch) and project; `shade` darkens what went away |

- **The scene owns its effects.** It keeps them as members, changes them in `fixed_update` and draws them in `render()`, so a paused scene's effects stand still. `{m_wave}` gives the draw a copy; `std::ref(m_wave)` does not.
- **Clamping.** A picture is clamped per pixel: a triangle that would show past the picture's edge is cut along it, so a neighbour on the atlas page never shows. A texture follows `wrap`.
- **The default grid** is the fewest cells with which a 128-pixel picture, turned in 3-D any way, strays less than half a pixel from its true projection. A triangle shows its part affinely, so a coarse grid bends the picture along each cell's diagonal. A larger picture needs more cells.
- **Checks** (exceptions): no scene; a rectangle or its far edges not finite; a grid outside 1–256; an empty effect; an atlas not registered or an index out of range; an unknown wrap; a texture drawn into itself; a source part outside the source or with no area; a corner not finite after the effects. Each built-in effect checks its own fields. An invalid atlas address, or a rectangle with no area, draws nothing.

:::note[The software renderer]
SDL's software renderer cuts every vertex to whole pixels before it draws. A gradient whose colours change between pixel edges, or a shape whose corners fall between them, then lands up to a pixel off, and neighbouring colours blend; GPU renderers keep the fractions and sample each pixel at its centre. The headless tests run on the software renderer, and check geometry there only where every vertex is whole.
:::

---

## 3. Depth-Sorted Batches (`<neutrino/video/world/sprite_batch.hh>`)

Immediate mode submits draws in **call order**. In top-down RPGs, 2.5D platformers, and isometric worlds, call order is not sufficient:

1. **The Painter's Problem:** An actor standing in front of another actor must be drawn on top of them, regardless of which entity's `update()` ran first.
2. **The Coordinate Collision Trap:** Games often fake layer sorting by adding arbitrary constants to the Y coordinate (e.g. `depth = pos.y + 1000` for capsules, `depth = pos.y + 2000` for particles). As soon as the map is taller than 1,000 units, a capsule at the top of the map draws *under* an actor at the bottom of the map.
3. **Z-Fighting on Ties:** When two sprites share the exact same depth, unstable sort algorithms cause them to flicker back and forth every frame.

`neutrino::sprite_batch` eliminates all three issues.

```mermaid
flowchart TD
    subgraph Queuing ["1. Collection (Unordered calls from Scene)"]
        E1["batch.add(pos, layer{0}, depth=120, hero_visual)"]
        E2["batch.add(pos, layer{0}, depth=80, tree_visual)"]
        E3["batch.add(pos, layer{1}, depth=10, spark_visual)"]
        E4["batch.add(pos, layer{0}, depth=80, rock_visual)"]
    end

    subgraph Sort ["2. Multi-Tier Stable Sort Key: (layer, depth, call_order)"]
        Key["Sorted Order:<br/>1. layer 0, depth 80 (tree) [insertion #2]<br/>2. layer 0, depth 80 (rock) [insertion #4 - stable tie]<br/>3. layer 0, depth 120 (hero) [in front of tree]<br/>4. layer 1, depth 10 (spark) [always over layer 0]"]
    end

    subgraph Projection ["3. Camera Transform (for world-space batch)"]
        Transform["pos_screen = to_screen(cam, plane, viewport, pos)<br/>final_scale = params.scale * cam.zoom"]
    end

    subgraph Flush ["4. Back-to-Front Flush"]
        Blit["Sequential draw_sprite() submissions to GPU backbuffer"]
    end

    Queuing --> Sort --> Projection --> Flush
```

### The 3-tier sort key

Every sprite queued in a batch is ordered by three criteria:

```text
Sort Key = (draw_layer, depth, call_order)
```

1. **`draw_layer` (Coarse Category Band):** An explicit ordering band. A sprite in `draw_layer{1}` will **always** draw above all sprites in `draw_layer{0}`, even if its continuous depth is `-9999.0f`.
2. **`depth` (Fine Continuous Depth):** Typically the entity's Y-coordinate (`pos.y`). Orders objects naturally within the same category band.
3. **`call_order` (Stable Tie-Breaking):** The batch uses `std::stable_sort`. If two sprites have identical `draw_layer` and identical `depth`, their submission order is strictly preserved. No flickering or Z-fighting occurs.

```cpp
#include <neutrino/video/world/sprite_batch.hh>

// Category bands defined by your game
enum class game_layer : int {
    shadows     = 0,
    decorations = 1,
    actors      = 2,
    projectiles = 3,
    particles   = 4,
};

neutrino::draw_layer to_layer(game_layer l) {
    return neutrino::draw_layer{static_cast<int>(l)};
}

// Queueing into the batch
batch.add(tree_pos,   to_layer(game_layer::decorations), tree_pos.y,   tree_visual);
batch.add(shadow_pos, to_layer(game_layer::shadows),     hero_pos.y,   shadow_visual);
batch.add(hero_pos,   to_layer(game_layer::actors),      hero_pos.y,   hero_state);
batch.add(spark_pos,  to_layer(game_layer::particles),   spark_pos.y,  spark_visual);
```

### Screen-space vs. Camera-aware batches

A `sprite_batch` operates in one of two modes depending on its constructor:

#### 1. Screen-Space Batch (Default)
```cpp
neutrino::sprite_batch hud_batch;
```
Positions added to `hud_batch` are literal integer render pixels. No camera, parallax, or zoom is applied. This is the natural sink for UI components, floating health text, or compositing into a target `texture`.

#### 2. World-Space Batch (Camera-Aware)
```cpp
neutrino::sprite_batch actor_batch(cam, viewport, plane);
```
Positions added to `actor_batch` are continuous `neutrino::world_point` coordinates. During `plan()` and `flush()`:
- Positions are transformed through [`to_screen()`](pathname:///api/) using the camera and layer parallax plane.
- The viewport's top-left corner is added automatically.
- The sprite's scale is multiplied by the camera zoom: `params.scale * cam.zoom`.

### The Plan & Flush lifecycle

A batch separates planning from drawing:

- **`batch.add(...)`**: Fast, unbuffered push to internal queue. Null options (`std::nullopt`) are safely ignored, allowing callers to pass lookup results directly without boilerplate guards.
- **`batch.plan()`**: Performs the stable sort and camera projection, returning a `std::vector<sprite_draw>`. It **does not draw** and does not clear the queue, allowing callers to inspect, debug, or pass draw commands to custom systems.
- **`batch.flush()`**: Calls `plan()`, iterates through the sorted vector, draws each valid entry via `draw_sprite()`, and clears the queue.

:::note[Resilient to asset errors]
`sprite_batch::flush()` follows the engine's no-throw draw policy: if a queued visual or animation state is invalid (e.g. uninitialized or expired lease), it is silently skipped as a no-op rather than throwing an exception or terminating the frame loop.
:::

---

## 4. The Camera Model & Parallax Plane Projection (`<neutrino/video/world/camera.hh>`)

In 2D tile engines, camera systems often suffer from **parallax drift**: when the camera pans, layers moving at different parallax speeds drift out of alignment, creating gaps between the background art and the playfield.

Neutrino prevents drift by formulating the camera as a **look-at target with an explicit parallax origin**:

```cpp
#include <neutrino/video/world/camera.hh>

neutrino::camera cam;
cam.target        = neutrino::world_point{640.0f, 360.0f}; // Look-at point shown at viewport center
cam.zoom          = 1.5f;                                  // Scale factor (>1 zooms in, <1 zooms out)
cam.parallax_rest = neutrino::world_point{0.0f, 0.0f};     // World point where all layers align
```

### The parallax projection math

When projecting a point `p` for a layer with parallax factor `f = (factor_x, factor_y)` and static offset `layer_offset`:

1. **Calculate the Effective Target:**
   ```text
   effective_target.x = rest.x + factor.x * (target.x - rest.x)
   effective_target.y = rest.y + factor.y * (target.y - rest.y)
   ```

   - When `factor = 1.0` (ordinary actor and tile layers), `effective_target = target`. The layer tracks the camera 1:1.
   - When `factor = 0.0` (distant sky or static wallpaper), `effective_target = rest`. The layer remains pinned to the rest origin regardless of where the camera travels.
   - When `target == rest`, `effective_target = rest` for **all** parallax factors. **Every parallax layer aligns perfectly at the rest point.**

2. **Project to Viewport Pixels:**
   The top-left world origin of the layer is found by backing off half the viewport:
   ```text
   layer_origin = effective_target - viewport / (2.0 * zoom) - layer_offset
   screen_pixel = round((p - layer_origin) * zoom)
   ```

```mermaid
flowchart LR
    Target["cam.target: (800, 400)<br/><i>Look-at center</i>"]
    Rest["cam.parallax_rest: (0, 0)<br/><i>Alignment anchor</i>"]
    
    subgraph ParallaxLayers ["Effective Layer Centers"]
        Sky["Sky Layer (f = 0.0)<br/>Effective: (0, 0)<br/><i>Completely static</i>"]
        Mtn["Mountains (f = 0.5)<br/>Effective: (400, 200)<br/><i>Half-speed scroll</i>"]
        Fore["Playfield (f = 1.0)<br/>Effective: (800, 400)<br/><i>Full-speed scroll</i>"]
    end

    Target & Rest --> Sky
    Target & Rest --> Mtn
    Target & Rest --> Fore
```

### Visibility culling

Before drawing tile layers or dispatching actor updates, query the camera's visible range:

```cpp
// 1. For finite tile layers: returns [x0, x1) x [y0, y1) clamped to grid bounds
neutrino::cell_range range = neutrino::visible_cell_range(world, tile_layer, cam, viewport.dimensions());

for (int y = range.y0; y < range.y1; ++y) {
    for (int x = range.x0; x < range.x1; ++x) {
        // Only iterate and render cells currently inside the camera's frustum
    }
}

// 2. For infinite / chunked maps: returns unclamped floor/ceil bounds for chunk intersection
neutrino::cell_range bounds = neutrino::visible_cell_bounds(world, layer_header, cam, viewport.dimensions());
```

---

## 5. Textures (`<neutrino/video/texture.hh>`)

A `neutrino::texture` is a GPU image you draw with `draw_texture()`. It is one type; its **access mode** decides how pixels get into it:

| `texture_access` | Pixels come from | Created with | Typical use |
|---|---|---|---|
| `fixed` | an `image`, uploaded once | `texture::from_image(img)` | backdrops, wallpapers, atlases |
| `streaming` | the CPU, rewritten each frame | `texture::create(size, texture_access::streaming)` | software canvases, palette effects |
| `target` | the GPU: neutrino draws land in it | `texture::create(size, texture_access::target)` | baked scenery, minimaps, render-to-texture |

Every texture starts nearest-filtered for crisp pixel art (`set_filter(texture_filter::linear)` to smooth). Calling an operation that doesn't match the mode -- `update()` on a fixed texture, `bind()` on a streaming one -- throws: it is a programming error.

A texture is drawn with the painter's blend mode, in the form its pixels need. Blended drawing into a transparent target leaves colour already multiplied by alpha in it, so a `target` texture is **premultiplied** and the others **straight** (`alpha_mode()`); neutrino picks SDL's blend from the two, so a composed texture keeps its translucent edges when it is drawn again. `set_alpha_mode()` says otherwise when the default is wrong — a target drawn into with `none` and translucent colour, an image exported premultiplied. `to_image()` always returns straight colour.

### Drawing a texture

```cpp
neutrino::draw_texture(tex);                                          // 1:1 at the origin
neutrino::draw_texture(tex, neutrino::rect{50, 50, 160, 120});        // stretched to a rectangle
neutrino::draw_texture(tex, neutrino::render_rect{x, y, 32.0f, 32.0f},
                       {.src = neutrino::rect{0, 0, 16, 16},          // a sub-rectangle
                        .flip = neutrino::sprite_flip::horizontal,
                        .rotation_degrees = 45.0f,                    // about the centre, or .pivot
                        .tint = neutrino::colors::red});              // colour/alpha for this draw only

// Map the texture onto any four corners (top-left, top-right, bottom-right, bottom-left):
neutrino::draw_texture_quad(tex, {tl, tr, br, bl});
```

`draw_texture` follows the same contract as every other call in `painter.hh`: float render-space coordinates, the `pixel_snap` policy, and draw-failure counting.

### Drawing into a target: `compose()` and `bind()`

Redrawing complex static geometry every frame wastes GPU fillrate. A static background, a procedurally generated minimap, or an ornate dialogue window should be **drawn once and reused**:

```cpp
#include <neutrino/video/texture.hh>
#include <neutrino/video/painter.hh>

auto rt_opt = neutrino::texture::create(neutrino::dim{320, 240}, neutrino::texture_access::target);
if (!rt_opt) {
    return; // the driver has no render-target support
}
neutrino::texture rt = std::move(*rt_opt);

// Compose once (e.g. on level load): everything drawn in the lambda lands in the texture.
rt.compose([&] {
    neutrino::draw_rect_fill(neutrino::rect{0, 0, 320, 240}, neutrino::colors::dark_slate_gray);
    neutrino::draw_circle_fill(neutrino::circle{160, 120, 80}, neutrino::colors::goldenrod);
    neutrino::draw_line(neutrino::point{0, 0}, neutrino::point{320, 240}, neutrino::colors::white);
}, /* clear = */ neutrino::colors::transparent);

// Draw the cached result every frame:
neutrino::draw_texture(rt);
```

`compose()` binds the texture as the render target, clears it (pass `std::nullopt` to keep the existing contents -- a persistent canvas), runs your function, and restores the previous target even if it throws. When the drawing doesn't fit in one function -- `begin()` / `end()` across separate calls -- hold the binding yourself:

```cpp
std::optional<neutrino::renderer_target_scope> m_painting;
void begin() { m_painting = m_board.bind(neutrino::colors::black); }
void end()   { m_painting.reset(); }   // previous target restored
```

When the drawing is a block in the middle of other code, `WITH_TARGET` binds the texture for that block, clearing it first if you give a colour:

```cpp
WITH_TARGET(m_board, neutrino::colors::black) {
    neutrino::draw_rect_fill(neutrino::rect{0, 0, 8, 8}, neutrino::colors::red);
}   // the previous target is bound again, also on return, break or an exception
```

Bindings nest, and inside one the coordinates are the texture's own pixels: (0, 0) is its top-left.

### Streaming textures

```cpp
auto canvas = neutrino::texture::create(neutrino::dim{320, 200}, neutrino::texture_access::streaming);
canvas->update(pixels);           // std::span<const std::uint32_t>, width * height, row-major
{
    auto px = canvas->lock();     // or write in place; uploaded when the lock ends
    px.row(10)[20] = 0xFF0000FFu; // RGBA8888
}
neutrino::draw_texture(*canvas, viewport);
```

### Reading pixels back

`target.to_image()` reads a target texture back into an `image`. `neutrino::screenshot()` (`<neutrino/video/texture/screenshot.hh>`) returns what the window shows -- every visible scene, drawn again at the window's size, opaque -- from anywhere a scene is not being drawn: `fixed_update()`, an event handler, a test. `neutrino::save_bmp(img, path)` writes either to disk:

```cpp
void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
    if (in.pressed(neutrino::key::f12)) {
        neutrino::save_bmp(neutrino::screenshot(), "shot.bmp");
    }
}
```

## 6. Layers and the Compositor

Headers: `<neutrino/video/painter/layer_ops.hh>`, `<neutrino/video/painter/composition.hh>`.

A scene is a logical part of your game — a menu, the gameplay, a game-over screen — and is drawn as it is over the scenes below it (see [Scenes](./scenes.md#how-scenes-are-drawn)). Everything visual a scene wants beyond plain drawing — an order that does not depend on call order, a fade, a shake, a picture kept between frames — it does with **layers**: textures it declares ahead of time and draws into in any order, combined by its **compositor**. Drawing stays immediate: nothing is recorded or sorted.

### Declaring layers

Declare them in the scene's constructor, normally in member initialisers. Declaration order is the z-order, whatever order you draw them in:

```cpp
#include <neutrino/video/painter/layer_ops.hh>

class level_scene : public neutrino::base_scene {
    neutrino::layer_id m_world{declare_layer()};          // under
    neutrino::layer_id m_hud{declare_layer()};            // over
    neutrino::layer_id m_map{declare_layer({.redraw = neutrino::redraw_mode::on_demand})};

    void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
        style_of(m_world).offset = m_shake.offset();      // the layer moves; nothing is redrawn
    }

    void render() override {
        WITH_LAYER(m_hud) {                               // drawn first, still on top
            draw_hud();
        }
        neutrino::push_layer(m_world);
        draw_world();
        neutrino::pop_layer();

        if (neutrino::needs_redraw(m_map)) {              // kept between frames: drawn when lost
            auto map = neutrino::scoped_layer(m_map);     // the same, as a scope
            draw_map();
        }

        draw_background();                                // no layer pushed: the base layer
    }
};
```

- **The base layer.** The first `declare_layer` also makes a base layer under every declared one; drawing with no layer pushed goes there, and it is drawn as it is. Drawing that must move or fade goes on a declared layer. A scene that declares no layer draws as before and pays nothing.
- **Pushes are balanced.** Every `push_layer` is ended by a `pop_layer` before `render()` returns — `WITH_LAYER(id) { ... }` and `scoped_layer` do it for you, also on `return` or an exception; a frame left with a layer pushed fails, naming it. Pushing a layer does not change the colour, blend or clip (part 7).
- **`layer_settings`:** `size` (the layer's own resolution; unset, the window's), `redraw` (`every_frame`, cleared at its first push each frame, or `on_demand`, kept between frames: a layer you redraw only when it changes or when `needs_redraw(id)` says it was lost) and `style`, how it is drawn when combined.
- **`clear()`** empties the current layer — the way to start an on-demand layer again.
- **Translucent drawing into a layer blends.** Layers are cleared to transparent and combined premultiplied, which the default `blend` leaves in them; drawn with `none`, a translucent colour is kept unmultiplied and comes out too bright.

### Layer style

`layer_style` says how a layer is drawn when the scene's layers are combined: `blend`, `opacity` (which fades colour as well as alpha), `tint`, `offset` (screen shake), a per-axis `scale` and `rotation_degrees` about an optional `pivot` (unset: the centre), `flip`, `source` (only part of the layer) and `destination` (where it lands). Positions and sizes are in render units; `source` is in the layer's own pixels for a layer with its own `size`, and must have area and lie inside the layer, or the scene's frame fails.

Give it at declaration as `layer_settings::style`, and change it at any time — in `fixed_update()`, in `render()` — through `style_of(id)`: the compositor reads it after `render()`. Animating it frame by frame is how a layer fades, shakes or turns; nothing is redrawn into the layer.

```cpp
// brix's plasma behind the options menu: one texel per 4x4 cell, stretched onto the board
m_plasma = declare_layer({.size = neutrino::dim{board.w / 4, board.h / 4},
                          .style = {.destination = board}});

style_of(m_menu).opacity = m_fade_in.value();             // the pause menu fades in
```

| `blend` | Use |
|---|---|
| `none` | a layer that covers everything: a plain copy |
| `blend` (default) | normal layers |
| `add` | glow, light, fire |
| `mul` | darkness, shadows: a transparent pixel leaves what is below unchanged |
| `mod` | tinting everything below; it is cleared to opaque white |

A layer is isolated: `mul` or `mod` draws inside it see only that layer — and only that scene: to dim the scenes below an overlay, the overlay draws a translucent rectangle.

**Effects.** A style can also hold [mesh effects](#meshes-neutrinovideopainterdraw_meshhh), `effects`, and their grid, `grid`. The layer is then combined through a mesh: the grid is laid where the flat fields put it (its `source` part, on its `destination` or in place, flipped, scaled and turned about the pivot, moved by the offset), the effects run on it in order, in render units, and the layer's texture is drawn through it, every corner's colour starting as the `tint`, its alpha as the `opacity`, with the style's blend. With no effects the layer is one quad, as before.

```cpp
style_of(m_board).effects = {std::ref(m_turn)};   // once: m_turn changes in fixed_update()
style_of(m_world).effects = {m_wobble};           // or a copy, set again when it changes
```

- **The grid**, unset, is sized from the layer: ⌈9 × √(L / 128)⌉ cells each way, 9 to 256, L the larger side of the rectangle the flat fields give, in render units — 21 × 21 for a layer 640 units wide, so a layer turned in 3-D strays under half a unit. Set it for a wave over many rows.
- **The effects are values the scene owns.** Change them through `style_of(id)` in `fixed_update()`, so a paused scene's layers stand still.
- **One effect over several layers** is the same effect in each layer's style: on the same rectangle with the same grid, they move alike, and a layer without it, a HUD, stays still. That holds under any presentation: a layer the size of the window is laid over the whole render area too, as one of its own size is. Where an overscan or a smaller window cuts the render area off, such a layer holds nothing, and the cells laid there are not drawn. One warp over several layers together is a compositor that `compose()`s them into one texture and draws it through the effect.
- **`draw_layer(id, style)`** in a compositor takes effects and a grid too: a layer can be drawn twice, once bent.
- **The mouse** reaches a UI on a bent layer through the flat fields only: it is clicked where the unbent layer would be.
- **Checked when the layer is combined:** no effect is empty, the grid is 1 to 256 each way, every corner is finite after the effects; with effects or without, a `source` has area and lies inside the layer.

### A compositor of your own

The default compositor draws each layer with content in declaration order, with its own style. Replace it to say anything a style cannot — a layer drawn twice, one left out, an effect over the result:

```cpp
#include <neutrino/video/painter/composition.hh>

// a water reflection: the world drawn a second time, mirrored and faded, under the HUD
set_compositor([this](neutrino::composition& c) {
    c.draw_layers(c.layers().front(), m_world);           // the base layer up to the world
    c.draw_layer(m_world, {.opacity = 0.3f, .offset = {0, m_water_y}, .flip = neutrino::flip_mode::vertical});
    c.draw_layer(m_hud);
});
```

- `layers()` lists the base layer, then the declared ones; `has_content(id)`, `draw_layer(id)`, `draw_layer(id, style)`, `draw_layers(first, last)` and `texture(id)` reach them; `below()` gives the pictures of the visible scenes below, bottom to top.
- The compositor runs right after `render()`, with the default painter state. The painter's draw functions draw onto the scene's picture meanwhile: a vignette, a debug overlay. Pushing a layer there fails: the layers are finished.
- A layer the compositor does not draw is not shown. `set_compositor(neutrino::default_compositor)` puts the default back.
- Drawing tutorials 06–11 (`tutorials/drawing/`) show one technique each: declared layers and their redraw modes, blend modes and trails, a shake and transitions through `style_of`, layers scrolled and wrapped by a compositor, a reflection and a heat haze drawn in strips, and a pause overlay that reads `below()`. Tutorial 12 (`12_night_lake`) puts them together in one scene. [Part 16](../tutorial/drawing/16-layer-effects-and-transitions.md) bends layers through effects in their styles.

---

## 7. The Painter State

Header: `<neutrino/video/painter/painter_state.hh>`.

The draw colour, the blend mode, the line style and the clip are the **painter state** — what every draw call reads. Each scene has its own: a new scene starts from the defaults (opaque black, `blend`, solid lines, no clip), what it sets stays until it changes it, and a colour set in one scene never reaches another. Set them as before (`set_draw_color()`, `set_draw_blend_mode()`, `set_line_style()`); save and restore them around a helper so its changes do not leak into the caller:

```cpp
#include <neutrino/video/painter/painter_state.hh>

void draw_panel(neutrino::rect area) {
    neutrino::painter_state s = neutrino::get_painter_state();
    s.clip = area;                                        // nothing outside it is drawn
    s.blend = neutrino::blend_mode::blend;                // whatever the caller set
    auto panel = neutrino::scoped_state(s);               // the caller's state is back at the end
    neutrino::draw_rect_fill(area, neutrino::color{0, 0, 0, 160});
}
```

- `push_state()` saves, `push_state(s)` saves and replaces the whole state, `pop_state()` restores; `scoped_state()` / `scoped_state(s)` pop for you, also on an exception, and `WITH_STATE() { ... }` / `WITH_STATE(s) { ... }` do it for a block. Each call into a scene — an update, an event, a frame — must pop what it pushes: one that ends with a push left fails, after the push is undone.
- **Draws set what they use at the call.** State set straight on the renderer through `native()` does not reach neutrino's draws.
- **The clip follows the painter**, not the target: it applies to whichever texture or layer is bound. A clip set straight on the renderer — by a UI backend — is kept while the painter has none.
- `line_style` is neutrino's own: `{.pattern = neutrino::line_pattern::dashed, .dash = 6, .gap = 3}`.

---

## 8. Putting It All Together: A Multi-Layer Scene Architecture

Here is how a real game scene coordinates offscreen render textures, camera-aware sprite batches, and immediate-mode UI:

```cpp
#include <neutrino/scene/base_scene.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/texture.hh>
#include <neutrino/video/world/camera.hh>
#include <neutrino/video/world/sprite_batch.hh>

class gameplay_scene final : public neutrino::base_scene {
public:
    void on_enter() override {
        // 1. Bake static backdrop into an offscreen render texture once
        m_backdrop = neutrino::texture::create(neutrino::dim{640, 360}, neutrino::texture_access::target);
        if (m_backdrop) {
            m_backdrop->compose([&] {
                bake_static_level_art();
            });
        }

        // 2. Configure camera
        m_cam.target = neutrino::world_point{320.0f, 180.0f};
        m_cam.zoom = 1.0f;
    }

    void render() override {
        const neutrino::rect viewport{0, 0, 640, 360};

        // Pass 1: Blit static baked backdrop (0 draw calls for individual tiles)
        if (m_backdrop) {
            neutrino::draw_texture(*m_backdrop);
        }

        // Pass 2: Depth-sorted gameplay actors using camera batch
        neutrino::world_layer_header actor_plane; // parallax = 1.0
        neutrino::sprite_batch actor_batch(m_cam, viewport, actor_plane);

        // Queue all active game entities
        for (const auto& enemy : m_enemies) {
            actor_batch.add(
                neutrino::to_world_point(enemy.position),
                neutrino::draw_layer{1}, // Actors band
                enemy.position.y,        // Y-depth sorting
                enemy.sprite.state()
            );
        }

        // Queue player
        actor_batch.add(
            neutrino::to_world_point(m_player.position),
            neutrino::draw_layer{1},
            m_player.position.y,
            m_player.sprite.state()
        );

        // Sorts by (layer, depth, call order), projects through camera, and draws
        actor_batch.flush();

        // Pass 3: Immediate-mode debug overlays (hitboxes & velocity vectors)
        if (m_show_debug) {
            for (const auto& enemy : m_enemies) {
                const auto sp = neutrino::to_screen(m_cam, viewport.dimensions(), neutrino::to_world_point(enemy.position));
                neutrino::draw_rect(neutrino::rect{sp.x - 16, sp.y - 32, 32, 32}, neutrino::colors::red);
            }
        }

        // Pass 4: Immediate-mode HUD in screen space
        draw_hud();
    }

private:
    void bake_static_level_art() {
        neutrino::draw_rect_fill(neutrino::rect{0, 0, 640, 360}, neutrino::colors::midnight_blue);
        // ... draw mountains, distant stars, etc. ...
    }

    void draw_hud() {
        // Literal render pixels: top-left HUD health bar
        neutrino::draw_rect_fill(neutrino::rect{20, 20, 200, 16}, neutrino::colors::dark_gray);
        neutrino::draw_rect_fill(neutrino::rect{22, 22, 150, 12}, neutrino::colors::crimson);
        neutrino::draw_rect(neutrino::rect{20, 20, 200, 16}, neutrino::colors::white);
    }

    neutrino::camera m_cam;
    std::optional<neutrino::texture> m_backdrop;
    // ... player and enemies ...
};
```

---

## Summary & Next Steps

Neutrino's drawing architecture is designed so you never fight the engine:
- Use **`color`** for every draw, **`fcolor`** for colour maths, and remember the palette is X11.
- Use **`painter.hh`** when you want simple, call-order drawing with zero setup.
- Use **`line_params`** for lines wider than a pixel, with gradients, ends and corners, the **curve functions** for their points, and **`fill_polygon`** for shapes.
- Use **`sprite_batch`** when entities need camera transforms and depth sorting across categorical bands.
- Use **`camera`** for drift-free look-at targeting and parallax math.
- Use a **target `texture`** to turn expensive repeated draws into a single `draw_texture()`.
- Use **layers** when parts of a scene must be ordered, faded, moved or redrawn on their own — `style_of(id)` animates them — and a **compositor** of your own for what a style cannot say.
- Use **`scoped_state()`** around helpers that change the colour, blend or clip.

For more details on how these pieces fit into the rest of the engine, continue to:
- **[Sprites](./sprites.md)** — how definitions, cache leases, and runtime instances feed into visuals.
- **[Coordinate spaces](./coordinate-spaces.md)** — the strong typing behind window, render, and world space.
- **[The frame](./the-frame.md)** — the simulation loop that drives `fixed_update` and `render`.
