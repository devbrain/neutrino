---
sidebar_position: 3
title: "Part 3: Camera & Parallax"
description: Scroll a world with a look-at camera that is painter state, follow the player smoothly, zoom, add parallax planes that line up, and draw only what the camera shows.
---

# Part 3: Camera & Parallax

In [Part 2: Drawing Order](./02-drawing-order.md) the world stood still on the screen. Now it scrolls.

You will build a wide world of trees, coins and ground tiles that a player walks across. The camera follows the player smoothly and zooms; two bands of scenery behind the world, clouds and hills, move slower than it; and a HUD stays put.

| What you see | How | Engine API |
|---|---|---|
| The world scrolls with the player | A look-at camera, set as painter state: every draw at a `world_pos` goes through it | `camera`, `set_camera`, `draw_picture(world_pos, ...)` |
| The camera lags a little and catches up | Exponential damping toward the player | `world_pos`, `world_delta` |
| Q and E zoom | The camera's `zoom`, which also scales what is drawn | `camera::zoom` |
| Clouds and hills move slower than the world | A camera per plane, made with `with_parallax()`, in a `WITH_STATE` block | `with_parallax`, `parallax_rest`, `WITH_STATE` |
| Endless scenery and ground | Only the tiles the camera shows are drawn | `visible_world_bounds` |
| A zoom bar that does not move | Drawn at points, which the camera does not touch | `draw_rect_fill(rect, ...)` |

The full source is `tutorials/drawing/03_camera_and_parallax.cc`. The reference is the [Camera](../../concepts/drawing/camera.md) concept page, and the [Coordinate spaces](../../concepts/coordinate-spaces.md) page for `world_pos` and its algebra.

---

## The theory

### A camera is a look-at point and a zoom

A `neutrino::camera` (`<neutrino/video/painter/camera.hh>`) has three fields:

{/* not an excerpt */}
```cpp
struct camera {
    world_pos target{};        // the world point shown at the centre of the layer drawn
    float zoom{1.0f};          // render pixels per world pixel: > 1 zooms in
    world_pos parallax_rest{}; // where every parallax plane lines up
};
```

A world position `p` lands at the render position

```text
render = (p - target) * zoom + size / 2
```

where `size` is the render size of what is being drawn, here the 640 × 360 canvas. The draw's own scale is multiplied by the zoom, so a picture zoomed in is drawn bigger as well as further from the centre.

With the camera's target at (320, 260) and zoom 1, a tree at (440, 260) lands at (120, 0) + (320, 180) = (440, 180). At zoom 2 it lands at (240, 0) + (320, 180) = (560, 180), drawn twice as large.

### The camera is painter state

`set_camera(c)` makes `c` part of the scene's painter state, alongside the draw colour and the blend mode. From then on the **type of the position** decides what it applies to:

- a draw at a `world_pos` goes through the camera;
- a draw at a `point`, a `rect` or a `render_pos` does not.

So the world and the HUD share one canvas: the world is drawn at `world_pos`, the HUD at points, and nothing has to be switched between them. A draw at a `world_pos` while the scene has set no camera fails.

### Parallax planes are cameras too

A plane far away moves slower than the world. `with_parallax(x, y)` gives the camera of such a plane: the target moved toward `parallax_rest`, to

```text
plane.target = parallax_rest + factor * (target - parallax_rest)
```

per axis, with the zoom and the rest kept. At factor 1 the plane moves with the world; at 0 it stays where the rest shows it; between them it lags.

Multiplying the camera's position by a factor would also make a plane slower, but then the planes only line up when the camera is at the world's origin, and art laid out anywhere else drifts away from the ground. With a rest point, every plane lines up wherever the target is the rest. This program makes the rest the player's starting position, so the scenery is laid out as seen from the start.

```mermaid
flowchart LR
    Rest["parallax_rest.x = 320<br/><i>the start</i>"]
    Target["target.x = 1120<br/><i>the player walked right</i>"]

    subgraph Planes ["Each plane's target.x"]
        Clouds["Clouds, factor 0.25:<br/>320 + 0.25 × 800 = 520"]
        Hills["Hills, factor 0.55:<br/>320 + 0.55 × 800 = 760"]
        World["World, factor 1:<br/>1120"]
    end

    Rest & Target --> Clouds
    Rest & Target --> Hills
    Rest & Target --> World
```

### Draw only what is shown

`visible_world_bounds(c)` gives the world area camera `c` shows on what is being drawn: its render size divided by the zoom, centred on the target. A world wider than the screen, or an endless one, draws only the tiles inside it.

---

## The mechanics

### Step 1: Two atlases from one sheet

What stands in the world (the player, trees, coins) is held by its bottom centre, so it stands on its position. The scenery is held by its top-left corner, the default, so tiles drawn side by side meet:

```cpp
[[nodiscard]] pictures load_pictures() {
    const neutrino::image sheet = neutrino::load_image(asset_path("arcade_platformer.png"));
    const neutrino::rect standing[] = {
        {0, 0, 32, 32},     // player_picture
        {208, 0, 48, 48},   // tree_picture
        {80, 112, 16, 16},  // coin_picture
    };
    // The backdrop, at the bottom left of the sheet, cut into two bands that meet: each
    // plane moves at its own speed. The ground tiles repeat every 16 pixels, so they tile.
    const neutrino::rect scenery[] = {
        {0, 184, 160, 78},  // clouds_picture
        {0, 262, 160, 42},  // hills_picture
        {216, 48, 16, 16},  // grass_picture
        {216, 80, 16, 16},  // dirt_picture
    };
    // Nearest filtering keeps the pixel art sharp at any zoom, and the tiles' edges clean.
    return pictures{
        neutrino::atlas::create(neutrino::build_atlas(neutrino::slice_image(sheet, standing,
                                                                            neutrino::anchor::bottom_centre)),
                                neutrino::atlas_texture_format::rgba, neutrino::texture_filter::nearest),
        neutrino::atlas::create(neutrino::build_atlas(neutrino::slice_image(sheet, scenery)),
                                neutrino::atlas_texture_format::rgba, neutrino::texture_filter::nearest),
    };
}
```

An atlas is filtered linearly unless told otherwise. Zoomed pixel art wants `texture_filter::nearest`: each source pixel stays a sharp square.

The scenery is drawn at twice its size in the sheet, and the sizes the program works with are in world pixels at that scale:

```cpp
// The scenery is drawn twice its size in the sheet.
constexpr float scenery_scale = 2.0f;
constexpr float backdrop_width = 160.0f * scenery_scale;  // both bands are 160 pixels wide
constexpr float clouds_height = 78.0f * scenery_scale;
constexpr float hills_height = 42.0f * scenery_scale;
constexpr float tile_size = 16.0f * scenery_scale;
```

### Step 2: The camera and the player

The camera and the player are members, both starting at the same point, which is also the parallax rest:

```cpp
pictures m_pictures = load_pictures();
// At the start the camera looks at the player, and that view is where the planes line
// up: their positions above are the world's as seen from there.
neutrino::camera m_cam{.target = start, .zoom = 1.0f, .parallax_rest = start};
neutrino::world_pos m_player = start;
```

with `constexpr neutrino::world_pos start{320.0f, ground_y};` and `ground_y` = 260, where the grass begins. The constructor scatters trees on the ground and coins above it, across a world much wider than the screen:

```cpp
camera_parallax_scene() {
    // Trees across a wide world, and coins floating above it.
    for (int x = -600; x <= 1800; x += 120) {
        m_trees.push_back(neutrino::world_pos{static_cast<float>(x), ground_y});
    }
    for (int x = -500; x <= 1700; x += 180) {
        m_coins.push_back(neutrino::world_pos{static_cast<float>(x), 190.0f});
    }
}
```

### Step 3: Movement, zoom and smooth tracking

```cpp
const float dt_sec = dt.count();
constexpr float move_speed = 220.0f;

// 1. The player moves with the arrows or WASD.
neutrino::world_delta step{};
if (in.held(neutrino::key::right) || in.held(neutrino::key::d)) step.x += move_speed * dt_sec;
if (in.held(neutrino::key::left)  || in.held(neutrino::key::a)) step.x -= move_speed * dt_sec;
if (in.held(neutrino::key::down)  || in.held(neutrino::key::s)) step.y += move_speed * dt_sec;
if (in.held(neutrino::key::up)    || in.held(neutrino::key::w)) step.y -= move_speed * dt_sec;
m_player += step;

// 2. Q zooms out, E zooms in: the zoom stays finite and positive.
if (in.held(neutrino::key::q)) m_cam.zoom = std::max(0.5f, m_cam.zoom - 0.7f * dt_sec);
if (in.held(neutrino::key::e)) m_cam.zoom = std::min(2.5f, m_cam.zoom + 0.7f * dt_sec);

// 3. The camera follows the player smoothly, with exponential damping.
const float blend = 1.0f - std::exp(-6.0f * dt_sec);
m_cam.target += (m_player - m_cam.target) * blend;
```

The strong types carry the meaning: the step is a `world_delta`, added to the player's `world_pos`; `m_player - m_cam.target` is the `world_delta` between them, and a fraction of it moves the target.

The damping closes the same share of the remaining gap each second, whatever the step length: `1 - exp(-6 dt)` per step. The camera never overshoots and slows as it arrives.

The zoom is clamped to 0.5–2.5. `set_camera()` throws for a zoom that is not finite and positive, so a zoom driven by input must never reach 0.

### Step 4: The planes, back to front

`render()` draws the sky, then each plane through a camera of its own, then the world through the scene's camera, then the HUD:

```cpp
void render() override {
    // The sky: a screen-space fill, under everything.
    neutrino::draw_rect_fill(neutrino::rect{0, 0, logical_width, logical_height}, sky);

    // 4. The planes, back to front, each through a camera of its own: a factor per axis,
    //    slower across, as fast up and down. WITH_STATE gives the scene's camera back at
    //    the end of each block.
    WITH_STATE() {
        draw_band(m_cam.with_parallax(0.25f, 1.0f), clouds_picture, ground_y + 20.0f - hills_height - clouds_height);
    }
    WITH_STATE() {
        draw_band(m_cam.with_parallax(0.55f, 1.0f), hills_picture, ground_y + 20.0f - hills_height);
    }

    // 5. The world itself, at parallax 1: the scene's camera.
    neutrino::set_camera(m_cam);
    draw_ground();
    // Call order: the trees, then the coins, then the player in front.
    for (const neutrino::world_pos& tree : m_trees) {
        neutrino::draw_picture(tree, m_pictures.standing.address(tree_picture), {.scale = 1.5f});
    }
    for (const neutrino::world_pos& coin : m_coins) {
        neutrino::draw_picture(coin, m_pictures.standing.address(coin_picture), {.scale = 1.8f});
    }
    neutrino::draw_picture(m_player, m_pictures.standing.address(player_picture), {.scale = 2.0f});

    // 6. The HUD, at points: the camera does not move it.
    render_hud();
}
```

The factors are per axis. Across, the clouds move a quarter as fast as the world and the hills a little over half as fast. Up and down they move with it (factor 1), so when the player walks up or down the hills stay on the ground. The hills' bottom edge is 20 pixels below the grass line, so it is always behind the ground tiles, and the clouds sit right on top of the hills.

`WITH_STATE() { ... }` saves the painter state at the start of the block and restores it at the end. `draw_band` sets a plane's camera inside the block, and the block ends with the previous camera back. The world then sets the scene's own camera explicitly with `set_camera(m_cam)`, because `m_cam` changes every step: the painter state holds a copy of the camera, not a reference to it.

The world's draws all take `world_pos` positions, so they go through the camera and their scales are multiplied by its zoom. Within the world, order is call order, as in part 2: the ground, then trees, then coins, then the player.

### Step 5: Repeating a band across what is shown

```cpp
// One band of the backdrop, its top at @p top, repeated across what @p plane shows.
void draw_band(const neutrino::camera& plane, std::size_t picture, float top) {
    neutrino::set_camera(plane);
    const neutrino::world_bounds shown = neutrino::visible_world_bounds(plane);
    for (float x = std::floor(shown.min.x / backdrop_width) * backdrop_width; x < shown.max.x; x += backdrop_width) {
        neutrino::draw_picture(neutrino::world_pos{x, top}, m_pictures.scenery.address(picture),
                               {.scale = scenery_scale});
    }
}
```

`visible_world_bounds(plane)` is the area this plane's camera shows. The first copy starts at the band-width boundary at or left of the area's left edge, and copies are drawn until the right edge is passed, so the band covers the screen at any position and any zoom.

### Step 6: Ground tiles, culled

```cpp
// A row of grass tiles at the ground line, and dirt below it down to the bottom of the
// screen: only the tiles the camera shows.
void draw_ground() {
    const neutrino::world_bounds shown = neutrino::visible_world_bounds(m_cam);
    const float first_x = std::floor(shown.min.x / tile_size) * tile_size;
    for (float y = ground_y; y < shown.max.y; y += tile_size) {
        if (y + tile_size <= shown.min.y) {
            continue;
        }
        const std::size_t tile = y == ground_y ? grass_picture : dirt_picture;
        for (float x = first_x; x < shown.max.x; x += tile_size) {
            neutrino::draw_picture(neutrino::world_pos{x, y}, m_pictures.scenery.address(tile),
                                   {.scale = scenery_scale});
        }
    }
}
```

The first row is grass, every row below it dirt, down to the bottom of what is shown. Rows wholly above the top of the screen are skipped, and each row runs only from the left edge of the shown area to its right edge. However wide the world, a frame draws about one screen's worth of tiles.

### Step 7: The HUD

```cpp
void render_hud() {
    // A panel showing the zoom.
    neutrino::draw_rect_fill(neutrino::rect{12, 12, 340, 24}, neutrino::color{0, 0, 0, 180});
    neutrino::draw_rect(neutrino::rect{12, 12, 340, 24}, neutrino::colors::white);

    const int zoom_bar_w = static_cast<int>((m_cam.zoom / 2.5f) * 60.0f);
    neutrino::draw_rect_fill(neutrino::rect{20, 18, zoom_bar_w, 12}, neutrino::colors::cyan);
    neutrino::draw_rect(neutrino::rect{20, 18, 60, 12}, neutrino::colors::light_gray);
}
```

The HUD is drawn after `set_camera(m_cam)`, with the camera still set, but at `rect` positions: the camera does not apply to them, and the panel stays in the corner.

---

## The engine side

- **The camera is per scene.** Each scene has its own painter state, so a camera set in one scene never reaches another. It stays set from frame to frame until the scene changes it.
- **Which draws use it.** This program draws only pictures in the world, but every draw that places something at a position has a form at a `world_pos` that goes through the camera: `draw_picture` and `draw_sprite`, the shape primitives (a rectangle at a `world_bounds`), `draw_line`, `draw_polyline` and `draw_rect` with `line_params`, `fill_polygon`, and `draw_text`. A shape's lengths, such as its radius, its width and its dashes, scale with the zoom; text keeps its own size. The same calls at a `point`, a `rect`, a `render_pos` or a `render_rect` do not go through the camera, and neither do curves, textures, raw geometry (`draw_geometry`) and meshes, which have no world form. A draw at a `world_pos` with no camera set throws. See [the camera](../../concepts/drawing/camera.md#world-positions-and-screen-positions).
- **The size is read at the draw.** `size / 2` in the formula is the render size of the target being drawn, read at each draw, and `visible_world_bounds()` reads it too. Drawn into a smaller layer, the same camera centres its target on that layer.
- **Checked when set.** `set_camera()` throws for a zoom that is not finite and positive, or a target or rest that is not finite; `with_parallax()` throws for a factor that is not finite.

---

## Build and run

Part 3 is a program of its own, not a part of the launcher:

```bash
cmake --build build --target neutrino_tutorial_drawing_03_camera
./build/bin/neutrino_tutorial_drawing_03_camera
```

It opens a 1280 × 720 window showing the 640 × 360 canvas, letterboxed. Escape pops its only scene, which ends the program.

| Key | Action |
|---|---|
| Arrows or W A S D | Move the player |
| Q | Zoom out (down to 0.5) |
| E | Zoom in (up to 2.5) |
| Escape | Quit |

Walk right and the trees and ground pass at the player's speed, the hills slower, the clouds slower still. Walk back to the start and every plane lines up as it did at the beginning. Zoom in and everything drawn through the camera grows about the centre of the screen, while the zoom bar in the corner stays the same size.

---

## Summary

- `camera` is a target, a zoom and a parallax rest. `set_camera()` makes it the scene's painter state, and every draw at a `world_pos` goes through it.
- The position's type decides: `world_pos` through the camera, `point` / `rect` / `render_pos` in screen space, so the HUD shares the canvas with the world.
- Smooth tracking is exponential damping of the target toward the player: `target += (player - target) * (1 - exp(-k dt))`.
- A parallax plane is `cam.with_parallax(x, y)`, drawn inside `WITH_STATE()` so the scene's camera comes back after it. Planes line up where the target is the rest.
- `visible_world_bounds(c)` is the world area `c` shows: draw only the tiles inside it.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to **[Part 4: Offscreen Render Textures](./04-render-textures.md)**.
