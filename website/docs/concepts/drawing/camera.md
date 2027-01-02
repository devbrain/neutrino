---
title: The camera
description: Drawing a world larger than the screen — the camera as painter state, world positions and how they reach the screen, pictures, shapes, lines and text drawn at world positions, following and zooming, parallax planes that line up, culling with visible_world_bounds, picking with to_world_coords and world_under, and labels that follow world objects.
---

# The camera

A game whose world is larger than the screen draws the world through a **camera**: a world point shown at the centre, and a zoom. Header: `<neutrino/video/painter/camera.hh>`.

```cpp
struct camera {
    world_pos target{};          // the world point shown at the centre of the target drawn
    float zoom{1.0f};            // render pixels per world pixel: above 1 zooms in
    world_pos parallax_rest{};   // where every parallax plane lines up
    camera with_parallax(float x, float y) const;
};
```

The camera holds no smoothing, no bounds and no shake: the game moves `target` and `zoom` itself, in `fixed_update()`, and the rest is a few lines of its own code (below).

---

## World positions and screen positions

`set_camera(c)` makes the camera [painter state](./painter.md#the-painter-state). From then on, **the position's type decides** what a draw goes through:

| Position | Goes through the camera | For |
|---|---|---|
| `world_pos`, `world_bounds` | yes | the world: tiles, characters, items, range rings |
| `point`, `rect`, `render_pos`, `render_rect` | no | the screen: the HUD, menus, a cursor |

```cpp
void render() override {
    neutrino::set_camera(m_cam);
    neutrino::draw_sprite(m_hero_pos, m_hero);                                         // a world_pos: through the camera
    neutrino::draw_circle(m_tower_pos, 48.0f, neutrino::colors::red);                  // a world_pos: 48 world pixels, times the zoom
    neutrino::draw_rect_fill(neutrino::rect{12, 12, 200, 16}, neutrino::colors::black);   // a rect: the screen
}
```

So the world and a HUD can share a layer and a camera, with nothing switched in between.

- **A world position `p` lands at `(p − target) × zoom + size / 2`**, where `size` is the render size of the target being drawn — the layer, or a bound texture or canvas — read at the draw. A picture's or a sprite's scale is multiplied by the zoom, then the pixel snap applies as for any position.
- **Pictures, sprites, shapes, lines and text take a `world_pos`**: `draw_picture`, `draw_sprite`, `draw_point`, `draw_line` and its `_aa`, `_thick`, `_dashed` and `_dotted` forms, `draw_arrow`, `draw_cross`, `draw_circle`, `draw_circle_fill`, `draw_triangle`, `draw_triangle_fill`, `draw_line` with `line_params`, `draw_polyline`, `fill_polygon` and `draw_text`. `draw_rect` and `draw_rect_fill` take a `world_bounds`, and so does `draw_rect` with `line_params`. Textures, geometry, meshes and curves take render positions only: convert their points with `to_render_coords` (below).
- **Shapes scale with the zoom; text does not.** Sizes, radii, arrow heads, widths and the line style's dash, gap, spacing and offset are times the zoom, so a world drawn at zoom 2 is the world at zoom 1 scaled. A call without a width draws one world pixel wide — zoom render pixels — and widths and pattern lengths are never under one render pixel, so a world zoomed out keeps its lines. Text at a `world_pos` lands where the camera shows its position, at the font's own size whatever the zoom.
- **A `world_pos` names a world pixel**, as a render position names a render pixel: a line runs through the centres of the world pixels it joins. The corners of an area — a `world_bounds`, the points of `fill_polygon` — are corners, where the camera puts them.
- **A draw at a `world_pos` with no camera set throws.**
- **Each scene has its own camera**, saved and restored with the rest of the painter state, and none until it sets one. A zoom that is not finite and positive, or a target that is not finite, throws at `set_camera`.

`world_pos` and the other world types (`world_delta`, `world_velocity`) are strong types: a world position cannot be passed where a render position belongs. See [Coordinate spaces](../coordinate-spaces.md) for the algebra and a worked projection.

---

## Following and zooming

A camera that snaps to the player each frame jitters with every step; one that eases after it feels smooth. Exponential damping moves it a fixed fraction of the way each second, whatever the frame rate:

```cpp
void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot&) override {
    const float blend = 1.0f - std::exp(-6.0f * dt.count());    // 6: how quickly it catches up
    m_cam.target += (m_player - m_cam.target) * blend;
    m_cam.zoom += (m_zoom_goal - m_cam.zoom) * blend;
}
```

**Keeping it inside the map.** Clamp the target so the camera never shows past the edges:

```cpp
const neutrino::dim screen = neutrino::render_size();
const float half_w = static_cast <float>(screen.width) / 2.0f / m_cam.zoom;
const float half_h = static_cast <float>(screen.height) / 2.0f / m_cam.zoom;
m_cam.target.x = std::clamp(m_cam.target.x, half_w, map_width - half_w);
m_cam.target.y = std::clamp(m_cam.target.y, half_h, map_height - half_h);
```

(For a map smaller than the screen at this zoom, centre it instead: `std::clamp` needs its low bound under its high one.)

**Zooming about the mouse.** Zoom changes the scale about the target, so the world under the mouse slides away. To keep it under the mouse, note the world point there, zoom, and move the target by how far that point moved:

```cpp
const neutrino::world_pos before = neutrino::to_world_coords(m_mouse, m_cam);
m_cam.zoom = std::clamp(m_cam.zoom * (wheel > 0 ? 1.25f : 0.8f), 0.25f, 4.0f);
const neutrino::world_pos after = neutrino::to_world_coords(m_mouse, m_cam);
m_cam.target += before - after;
```

[Drawing tutorial, part 3](../../tutorial/drawing/03-camera-and-parallax.md) follows a player across a wide world and zooms with the wheel.

---

## Parallax planes

Far scenery should move slower than the world when the camera pans. Many engines drift: the planes slide out of alignment with the playfield over a long pan. Neutrino lines them up explicitly: `parallax_rest` is the camera target at which every plane lines up.

**A parallax plane is another camera.** `with_parallax(x, y)` returns the camera of a plane that moves `x` times as fast across and `y` times as fast up and down:

```text
plane.target = rest + factor × (target − rest)        // per axis; zoom and rest kept
```

| Factor | The plane |
|---|---|
| 0 | stays where the rest shows it, wherever the camera goes: a sky |
| 0.25, 0.5 | moves slower than the world: mountains, hills |
| 1 | moves with the world |
| above 1 | moves faster: foreground leaves |

When the camera's target is the rest, every plane's target is the rest, so all planes line up there. Draw each plane with its camera set, inside `WITH_STATE` so the scene's camera is back afterwards:

```cpp
void render() override {
    WITH_STATE() {
        draw_band(m_cam.with_parallax(0.25f, 1.0f), clouds);      // a quarter as fast across
    }
    WITH_STATE() {
        draw_band(m_cam.with_parallax(0.55f, 1.0f), hills);
    }
    neutrino::set_camera(m_cam);                                   // the world: parallax 1
    draw_world();
}
```

A plane can also be a [layer](./layers.md) drawn once and scrolled by its [compositor](./compositor.md#scrolling-a-layer-for-ever): cheaper when the plane is complex and wraps.

---

## Culling

`visible_world_bounds(camera)` is the world area the camera shows on the bound target: its render size divided by the zoom, centred on the target. Draw only what lies in it:

```cpp
void draw_tiles() {
    const neutrino::world_bounds shown = neutrino::visible_world_bounds(m_cam);
    const int x0 = std::max(0, static_cast <int>(std::floor(shown.min.x / tile)));
    const int y0 = std::max(0, static_cast <int>(std::floor(shown.min.y / tile)));
    const int x1 = std::min(map_w - 1, static_cast <int>(std::floor(shown.max.x / tile)));
    const int y1 = std::min(map_h - 1, static_cast <int>(std::floor(shown.max.y / tile)));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            neutrino::draw_picture(neutrino::world_pos{x * tile, y * tile}, m_tiles.address(m_map[y][x]));
        }
    }
}
```

A map ten screens wide then costs one screen of draws. `shown.contains(p)` tests one point; give objects a margin of their size, so one half on screen is still drawn.

---

## Between world and screen

Two functions convert through a camera without drawing:

| Call | Gives |
|---|---|
| `to_render_coords(world_pos p, camera c)` | where `c` shows the world point `p`: a `render_pos` |
| `to_world_coords(render_pos p, camera c)` | the world point `c` shows at `p`: a `world_pos` |

Both read the size of the bound target, as drawing does: in `render()`, the layer being drawn; elsewhere, the render size. They take the camera as an argument, so `fixed_update()` can use them without the painter state.

:::note[A world on a layer with a size of its own, or on part of the screen]
Outside `render()` both functions centre the camera on the middle of the render area. A world drawn on a layer with [a size of its own](./layers.md#a-resolution-of-its-own) — 320 × 180 under a 640 × 360 screen — or on a layer its style places elsewhere, such as a split-screen view on its `destination`, is centred on the middle of that layer. There, pick with the scene's `world_under(layer, p, camera)`: it undoes the layer's style as the default compositor draws it — source, destination, flip, scale, rotation, pivot, offset — and then the camera, with the layer's size:

```cpp
// m_world = declare_layer({.size = neutrino::dim{320, 180}}), stretched over the 640 × 360 screen;
// mouse: the pointer's render_pos
if (const std::optional <neutrino::world_pos> under = world_under(m_world, mouse, m_cam)) {
    select_at(*under);
}
```

- **It gives nothing off the layer**: outside the part of it drawn (its `source`, or all of it), or anywhere while a scale of 0 hides it.
- **On a layer drawn as it is**, it gives what `to_world_coords` gives. The base layer may be named.
- **Mesh effects are not undone**: on a bent layer it picks where the unbent layer would be.
- **Call it in `fixed_update()` or `handle_event()`**, or in `render()` outside a layer with a size of its own: `p` is read against the bound target, as the layer's style is.
- It is a protected member of `base_scene`, as `style_of` is: the layers are the scene's.

Clamp such a camera with the layer's size, as `visible_world_bounds` does inside `WITH_LAYER`.
:::

**Picking.** The pointer arrives in render units (the input snapshot's mouse position, or an event's point through `to_render_coords`); the world point under it is what a click picks:

```cpp
const neutrino::world_pos under = neutrino::to_world_coords(mouse_render_pos, m_cam);
const int tile_x = static_cast <int>(std::floor(under.x / tile));
const int tile_y = static_cast <int>(std::floor(under.y / tile));
```

**Labels that follow the world.** A name over a character, a damage number over an enemy: `draw_text` at a `world_pos` puts the text where the camera shows that position, at the font's own size whatever the zoom, so the label stays readable:

```cpp
neutrino::draw_text(m_enemy_pos - neutrino::world_delta{0.0f, 24.0f}, m_name, m_font,
                    {.align = neutrino::text_align::center});    // its top centre 24 world pixels above
```

The 24 world pixels grow with the zoom; the text does not. For a gap that stays the same on screen, step from `to_render_coords(m_enemy_pos, m_cam)` in render units and draw at a `point`:

```cpp
const neutrino::render_pos at = neutrino::to_render_coords(m_enemy_pos, m_cam);
neutrino::draw_text(neutrino::point{static_cast <int>(at.x), static_cast <int>(at.y) - 24}, m_name, m_font,
                    {.align = neutrino::text_align::center});
```

---

## Several cameras

A camera is a value, so a scene can draw with several: one per parallax plane, one for a minimap drawn into a texture, one per player in split screen. Set each inside `WITH_STATE`: a camera is painter state, and a layer push does not save or restore it. Because the projection uses the size of the target being drawn, a camera set while a minimap texture is bound centres its target on the minimap.

---

## Next

- [Meshes and effects](./meshes-and-effects.md): pictures bent through a grid.
- [Maps](../../howto/maps.md): tile maps, scrolling, minimaps and fog of war.
