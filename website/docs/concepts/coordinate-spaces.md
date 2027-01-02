---
sidebar_position: 4
title: Coordinate spaces
description: Window, render, and world space — and the compile-time type system that keeps them from mixing.
---

# Coordinate spaces

In many 2D game engines, every coordinate, offset, and rate is represented as a plain pair of floats
(`vec2`, `point`, or `float x, y`). This simplicity comes with subtle, silent bugs:

- **Adding two positions:** Adding position (100, 50) to (200, 30) produces (300, 80), which has no
  geometric meaning, but compiles without warning.
- **Conflating position and velocity:** Passing a target position where a velocity was expected, or
  fabricating `(target - current) / dt` without clamping, causing catastrophic velocity spikes or wall-pinning freezes.
- **Mixing display spaces:** Passing raw window mouse coordinates into gameplay logic without accounting
  for HiDPI scaling or letterboxing, producing a cursor that drifts across different monitors.

Neutrino solves this at compile time using **distinct strong types** for each quantity and space.

For a practical introduction to window points, drawable pixels, logical canvases, and
input mapping, start with [window and renderer coordinates](./window-and-renderer-coordinates.md).
This page connects those spaces to world coordinates and the quantity type system.

```mermaid
flowchart LR
    subgraph OS ["Window Space (window_pos)"]
        WinMouse["SDL Pointer Input<br/><i>(Window points, e.g. 1280x800)</i>"]
    end

    subgraph Presentation ["Render Space (render_pos)"]
        HUD["Virtual Canvas / HUD<br/><i>(Fixed design size, e.g. 640x360)</i>"]
    end

    subgraph Simulation ["World Space (world_pos)"]
        Actors["Player, Enemies, Physics<br/><i>(Unbounded simulation units)</i>"]
        Map["Tile World Layers<br/><i>(TMX geometry)</i>"]
    end

    WinMouse -->|"to_render_coords()<br/>Un-letterbox & scale"| HUD
    HUD -->|"to_window_coords()<br/>Letterbox & scale"| WinMouse
    Actors -->|"draw at a world_pos,<br/>through set_camera()"| HUD
    Map -->|"drawn through the camera"| HUD
```

---

## The three spaces

| Space | Type | Origin (0, 0) | Units | Represents |
|---|---|---|---|---|
| **Window space** | [`neutrino::window_pos`](pathname:///api/) | Top-left of the window's client area | Window coordinates (points) | Mouse positions reported by SDL; these need not equal drawable pixels on HiDPI displays. |
| **Render space** | [`neutrino::render_pos`](pathname:///api/), `render_delta`, `render_rect` | Top-left of the canvas | Logical drawing units, or drawable pixels in the default reflow view | Coordinates used for drawing and hit testing: the logical canvas when one is set. |
| **World space** | [`neutrino::world_pos`](pathname:///api/), `world_delta`, `world_velocity`, `world_bounds` | Arbitrary origin (0, 0) | Simulation units | Unbounded continuous coordinates where physics bodies, tiles, and actors exist. |

Window space has positions only. Render space has offsets and rectangles as well, with the
world's algebra (see [render space has the same algebra](#render-space-has-the-same-algebra)).

---

## 1. Window to Render Space (Presentation & Input)

When configuring a Neutrino application, you typically specify a **logical design resolution** (e.g. `640 x 360`):

```cpp
neutrino::application_config cfg;
cfg.logical_size = neutrino::dim{640, 360};
cfg.scale = neutrino::scale_mode::letterbox; // or integer_scale
```

This guarantees your game draws to a stable, predictable canvas regardless of whether the player runs on a 1080p monitor, a 4K display, or an ultrawide screen.

Mouse positions arrive in **window coordinates**, which can differ from drawable pixels.
For example, a window measuring `640 x 400` points can have a `1280 x 800` pixel drawable
on a HiDPI display. `to_render_coords()` accounts for that density difference and for logical
presentation. Raw SDL touch events use normalized coordinates; convert them to window
coordinates before using this mapping.

```mermaid
flowchart TD
    subgraph Window ["OS Window: 1280 x 800 (16:10 aspect ratio)"]
        direction TB
        TopBar["Top Letterbox Bar: 40px tall (black margin)"]
        subgraph Canvas ["Virtual Render Canvas: 1280 x 720 (16:9 scaled by 2.0x)"]
            GameContent["<b>Game Render Area (640 x 360 logical)</b><br/>Center: (320, 180) in render space"]
        end
        BotBar["Bottom Letterbox Bar: 40px tall (black margin)"]
    end
```

### Numeric Walkthrough: The Letterbox Trap

Suppose your game has a logical design canvas of `640 x 360` (16:9 aspect ratio), and runs
in a `1280 x 800` window under `scale_mode::letterbox`. For this example, assume a pixel
density of 1, so window points and drawable pixels coincide:

1. **Calculate the Uniform Scale Factor (S):**
   The canvas expands to fill the width (`1280 px`):
   ```text
   S = 1280 / 640 = 2.0
   ```
2. **Calculate Scaled Dimensions:**
   ```text
   scaled_w = 640 * 2.0 = 1280 px
   scaled_h = 360 * 2.0 = 720 px
   ```
3. **Calculate Black Bars (Pillarbox/Letterbox Offset):**
   The total window height is `800 px`, leaving `800 - 720 = 80 px` of unused vertical space:
   ```text
   offset_y = (800 - 720) / 2 = 40 px
   offset_x = 0 px
   ```

#### Case A: Correct Mapping via `to_render_coords()`
The user clicks the physical center of their laptop window:
```text
win_pos = (640.0, 400.0)
```

Neutrino converts this using `to_render_coords()`:
```text
render_x = (win_x - offset_x) / S = (640.0 - 0.0) / 2.0 = 320.0
render_y = (win_y - offset_y) / S = (400.0 - 40.0) / 2.0 = 180.0
```

The result is `render_pos{320.0f, 180.0f}` — the exact center of your `640 x 360` canvas.

#### Case B: Passing Unconverted Window Coordinates
If your game passed the raw window coordinates `(640.0, 400.0)` directly into gameplay:
- `x = 640.0` is the extreme right edge of your canvas.
- `y = 400.0` is `40 px` below the bottom of the screen!
- A player clicking the center of their screen would shoot or click entirely outside the game canvas!

### Code: Converting between Input Spaces

In Neutrino, `to_render_coords` and `to_window_coords` are strongly typed templates:

```cpp
#include <neutrino/video/device.hh>
#include <neutrino/coordinates.hh>

// Window space -> Render space (Input conversion):
neutrino::window_pos mouse_win{640.0f, 400.0f};
neutrino::render_pos mouse_render = neutrino::to_render_coords(mouse_win);
// mouse_render == {320.0f, 180.0f}

// Render space -> Window space (e.g. positioning native OS popups or IME):
neutrino::window_pos back_to_win = neutrino::to_window_coords(mouse_render);
// back_to_win == {640.0f, 400.0f}
```

The [`input_snapshot`](./input.md) passed to a scene's `fixed_update()` and to Simplex's
`on_update()` has already converted pointer input for you. For example, in a scene:

```cpp
void my_scene::fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pointer().on_screen) {
        // in.pointer().render is ALREADY in render space (320.0f, 180.0f)
        neutrino::render_pos cursor = in.pointer().render;
    }
}
```

---

## 2. World Space Quantity Algebra

Inside world space, Neutrino separates **locations**, **displacements**, **rates**, and **time** into distinct C++ types:

```mermaid
flowchart TD
    PosA["<b>world_pos</b> (Place A)"]
    PosB["<b>world_pos</b> (Place B)"]
    Delta["<b>world_delta</b> (Offset / Gap)"]
    Vel["<b>world_velocity</b> (Rate: units/sec)"]
    Time["<b>world_seconds</b> (Duration)"]

    PosB -->|"PosB - PosA"| Delta
    PosA -->|"PosA + Delta"| PosNew["<b>world_pos</b> (New Place)"]
    Delta -->|"Delta + Delta<br/>Delta * scale"| Delta
    Vel -->|"Vel * Time"| Delta
    Delta -->|"Delta / Time"| Vel
```

### The Algebraic Rules

| Operation | Formula | Result Type | Meaning |
|---|---|---|---|
| **Difference of Places** | `world_pos - world_pos` | `world_delta` | The geometric offset / displacement vector between two places. |
| **Displacement of a Place** | `world_pos + world_delta` | `world_pos` | Moving a place by an offset produces a new place. |
| **Combining Offsets** | `world_delta + world_delta` | `world_delta` | Combining two displacements. |
| **Scaling an Offset** | `world_delta * float` | `world_delta` | Stretching or shortening a displacement vector. |
| **Rate Integration** | `world_velocity * world_seconds` | `world_delta` | Speed × Time = Distance traveled. |
| **Rate Differentiation** | `world_delta / world_seconds` | `world_velocity` | Distance ÷ Time = Effective speed. |

### Operations Rejected at Compile Time

The whole purpose of strong typing is that nonsensical geometric operations **refuse to compile**:

```cpp
#include <neutrino/coordinates.hh>

using namespace neutrino;

world_pos a{100.0f, 50.0f};
world_pos b{140.0f, 80.0f};
world_delta move{10.0f, 0.0f};
world_velocity vel{120.0f, 0.0f};
world_seconds dt{1.0f / 60.0f};

// COMPILE ERRORS:
// world_pos error1 = a + b;           // Adding two locations is geometrically meaningless!
// world_pos error2 = move - a;        // Cannot subtract a position from an offset!
// auto error3 = a * 2.0f;             // A location cannot be doubled!
// auto error4 = a / dt;               // A location divided by time is nonsense!
// world_pos error5 = a + vel;         // Cannot add velocity to position without integrating over dt!
```

### Render space has the same algebra

Render space separates places from offsets in the same way. A `render_delta` is an offset in
render units: the gap between two render positions, a point measured from another (a pivot
inside a rectangle), or a layer's shake (`layer_style::offset`). A `render_rect` is a rectangle
in render units, its corner and size floats, since fractions are meaningful under scaled
presentation: where a layer lands (`layer_style::destination`), or a rectangle `draw_rect()`
draws in floats.

| Operation | Result type |
|---|---|
| `render_pos - render_pos` | `render_delta` |
| `render_pos + render_delta`, `render_pos - render_delta` | `render_pos` |
| `render_delta + render_delta`, `render_delta - render_delta`, `-render_delta` | `render_delta` |
| `render_delta * float` | `render_delta` |

A `render_delta` has `length()`, `length_sq()` and `normalized()`, as a `world_delta` has. Two
render positions do not add, and the spaces do not mix: a `world_delta` does not move a
`render_pos`. There is no render velocity: a rate belongs to the simulation, in world space.

```cpp
const neutrino::render_pos grab{100.0f, 40.0f};
const neutrino::render_pos now = in.pointer().render;
const neutrino::render_delta dragged = now - grab;          // how far the pointer moved
const neutrino::render_pos panel_at = m_panel_start + dragged;

style_of(m_world).offset = neutrino::render_delta{2.5f, -1.0f};   // a shake, in fractions too
style_of(m_map).destination = neutrino::render_rect{8.0f, 8.0f, 160.0f, 90.0f};

// neutrino::render_pos wrong = grab + now;                  // does not compile
```

`to_render_rect(rect)` turns a rectangle of whole units into a `render_rect`.

---

## 3. Numeric Walkthrough: Motion and Integration

Let's walk through concrete physics numbers for a character moving toward a target in a top-down game.

### Step 1: Calculating Distance and Direction
A character is at position A, aiming toward target B:
```text
A = world_pos{100.0f, 50.0f}
B = world_pos{140.0f, 80.0f}
```

1. **Displacement Vector:**
   ```text
   diff = B - A = {140.0 - 100.0, 80.0 - 50.0} = world_delta{40.0f, 30.0f}
   ```
2. **Euclidean Distance (Length):**
   ```text
   dist = diff.length() = sqrt(40.0^2 + 30.0^2) = sqrt(1600 + 900) = 50.0 units
   ```
3. **Normalized Direction Vector:**
   ```text
   dir = diff.normalized() = {40.0 / 50.0, 30.0 / 50.0} = world_delta{0.8f, 0.6f}
   ```
   *(Note: `world_delta{}.normalized()` safely yields `{0.0f, 0.0f}` without producing `NaN` on zero vectors).*

### Step 2: Velocity and Time Integration
The character has a movement speed of `150.0 units/second`. A direction is an offset, not a
rate, so it becomes a velocity explicitly:
```text
vel = world_velocity{dir.x, dir.y} * 150.0f = world_velocity{0.8 * 150.0, 0.6 * 150.0} = world_velocity{120.0f, 90.0f}
speed = vel.speed() = sqrt(120.0^2 + 90.0^2) = 150.0 units/sec
```

The simulation advances by a fixed tick, by default `120 Hz` (`dt = 1/120 s ≈ 0.008333 s`,
`application_config::fixed.period`):
```text
step_offset = vel * dt = {120.0 * (1/120), 90.0 * (1/120)} = world_delta{1.0f, 0.75f}
```

### Step 3: Updating Position
Adding the displacement to the original location gives the new position:
```text
A_new = A + step_offset = {100.0 + 1.0, 50.0 + 0.75} = world_pos{101.0f, 50.75f}
```

In C++ code:
```cpp
world_pos player_pos{100.0f, 50.0f};
world_pos target_pos{140.0f, 80.0f};

world_delta diff = target_pos - player_pos;          // {40.0f, 30.0f}
world_delta dir = diff.normalized();                 // {0.8f, 0.6f}

world_velocity vel = world_velocity{dir.x, dir.y} * 150.0f;  // {120.0f, 90.0f}
world_seconds dt{1.0f / 120.0f};

world_delta step = vel * dt;                         // {1.0f, 0.75f}
player_pos += step;                                  // {101.0f, 50.75f}
```

---

## 4. The Obstacle Problem: Effective Velocity

Keeping `world_delta` and `world_velocity` apart answers a problem every game with a paddle that follows the mouse meets, as Krypton Egg (KE), a brick breaker, does:

### The Naive Way
The paddle follows the mouse's position, but a physics API that takes only a velocity must be given one.
The naive way makes one from the position difference:
```text
V_synthetic = (target_pos - current_pos) / dt
```

Consider what happens when the paddle reaches a side wall:
- Current paddle position: `x = 100.0`
- Mouse moved far past the wall: `target_x = 400.0`
- Position difference: `delta_x = 300.0`
- Over `dt = 1/60 s`:
  ```text
  V_x = 300.0 / (1/60) = 300.0 * 60 = 18,000.0 units/second!
  ```

The paddle is handed an artificial speed of **`18,000 pixels/second`**.
Every move is swept, so the paddle does not pass through the wall, but it jams against it: the velocity left after the contact, and everything worked out from it, starts from that spike ([Velocities and targets](./physics.md#velocities-and-targets) explains the targets that avoid it).

### The Solution: Effective Velocity
In a robust physics system, bodies request displacements (`move_by(world_delta)`).
After collision resolution against solid obstacles, the physics engine reports how far the body **actually** moved:

```cpp
world_delta requested_move{2.0f, 0.0f};
world_seconds dt{1.0f / 60.0f};

// A wall blocks the body after only 0.5 units:
world_delta actual_move{0.5f, 0.0f};

// Differentiating the move over time calculates the EFFECTIVE velocity:
world_velocity effective_vel = actual_move / dt;
// effective_vel == {30.0f, 0.0f} units/second (NOT 18,000!)
```

Dividing `world_delta` by `world_seconds` yields the exact velocity to retain for momentum and restitution on the next frame.

---

## 5. World to Render Space: the Camera

Game worlds are vast; the canvas is bounded. Turning a world position into a render position is
the job of the **camera** (`<neutrino/video/painter/camera.hh>`): the world point shown at the
centre of the layer being drawn, and a zoom.

```mermaid
flowchart LR
    WorldActor["Actor in World<br/><code>world_pos{1280.0, 490.0}</code>"]
    Camera["Camera target:<br/><code>world_pos{1200.0, 450.0}</code><br/>Zoom: 1.0x"]
    ScreenTarget["Render Canvas (640x360)<br/>Canvas Center: (320.0, 180.0)<br/><b>Render pixel: (400.0, 220.0)</b>"]

    WorldActor -->|"Offset from target:<br/>(+80.0, +40.0)"| Camera
    Camera -->|"Center on canvas"| ScreenTarget
```

A world position `p` becomes the render position

```text
render = (p - target) * zoom + size / 2
```

where `size` is the render size of the layer being drawn, read at the draw.

### Numeric Walkthrough: Camera Transformation

1. **World Setup:**
   - Player position: `player_pos = world_pos{1200.0f, 450.0f}`
   - Enemy position: `enemy_pos = world_pos{1280.0f, 490.0f}`
   - Camera tracks the player: `target = world_pos{1200.0f, 450.0f}`
   - Canvas size: `640 x 360` (half of it is `{320.0f, 180.0f}`)
2. **Calculate Relative Offset:**
   ```text
   offset_world = enemy_pos - target = {1280.0 - 1200.0, 490.0 - 450.0} = world_delta{+80.0f, +40.0f}
   ```
3. **Apply Camera Zoom (Z = 1.0×):**
   ```text
   render_pos = (offset_world * Z) + size / 2 = {80.0 + 320.0, 40.0 + 180.0} = render_pos{400.0f, 220.0f}
   ```
4. **Effect of 2.0× Zoom:**
   Under 2.0× zoom, the relative offset doubles:
   ```text
   render_pos = {(80.0 * 2.0) + 320.0, (40.0 * 2.0) + 180.0} = render_pos{480.0f, 260.0f}
   ```

### The camera is painter state

A scene sets its camera with `set_camera()`, and from then on the **type of a position** decides
whether a draw goes through it: a draw at a `world_pos` does, scaled by the zoom; a draw at a
`point` or a `render_pos` does not. The world and the HUD can share a layer:

```cpp
#include <neutrino/video/painter.hh>
#include <neutrino/video/sprite.hh>

void render() override {
    neutrino::set_camera(m_cam);                                    // painter state, per scene
    neutrino::draw_sprite(m_enemy_pos, m_enemy);                    // a world_pos: through the camera
    neutrino::draw_picture(neutrino::point{8, 8}, m_icons.address(0));   // a point: screen space
}
```

A draw at a `world_pos` before the scene has set a camera throws. The camera is saved and
restored with the rest of the [painter state](./drawing/painter.md#the-painter-state), and a parallax
plane is another camera, made with `with_parallax()`; see
[the camera and parallax](./drawing/camera.md#parallax-planes).

### Both ways: `to_render_coords` and `to_world_coords`

The camera's projection is a call, and so is its inverse:

```cpp
#include <neutrino/video/painter/camera.hh>

// Where the camera shows a world point: a HUD label that follows an enemy
const neutrino::render_pos over = neutrino::to_render_coords(m_enemy_pos, m_cam);
// The world point under the pointer: what a click picks
const neutrino::world_pos under_pointer = neutrino::to_world_coords(in.pointer().render, m_cam);
```

`to_world_coords()` is `target + (r - size / 2) / zoom`. Both read `size` as
`visible_world_bounds()` does: the layer being drawn while `render()` runs, the render size
elsewhere, in `fixed_update()` for one. Outside `render()` they hold for a scene that draws its
world straight into the canvas, or into a layer the size of the canvas.

A world drawn into a layer with a size of its own, or one its style places elsewhere (a
split-screen view on its destination, a map stretched over part of the screen), is picked with
the scene's `world_under(layer, p, camera)`. It undoes the layer's style as the default compositor
draws it, which gives the point in the layer's own units, then the camera with the layer's size;
it gives nothing where `p` is off the layer. On a layer drawn as it is, it is
`to_world_coords(p, camera)`.

```cpp
// In the scene: the world point under the pointer in the right-hand view
if (const std::optional<neutrino::world_pos> picked =
        world_under(m_right_view, in.pointer().render, m_right_camera)) {
    select_at(*picked);
}
```

`p` is in the scene's render space, as the pointer is. Call it in `fixed_update()` or
`handle_event()`, or in `render()` outside a layer with a size of its own. Mesh effects are not
undone.

---

## 6. Axis-Aligned World Bounds (`world_bounds`)

For spatial queries, collision volumes, and culling, Neutrino provides [`world_bounds`](pathname:///api/).
`visible_world_bounds(camera)` returns one: the world area the camera shows on the layer being
drawn, which is what a game culls with.

```cpp
struct world_bounds {
    world_pos min{};
    world_pos max{};

    [[nodiscard]] constexpr world_delta size() const noexcept { return max - min; }
    [[nodiscard]] constexpr world_pos centre() const noexcept {
        return {(min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f};
    }
    [[nodiscard]] constexpr bool contains(world_pos p) const noexcept;
    [[nodiscard]] constexpr bool intersects(world_bounds o) const noexcept;
};
```

Notice the return types:
- `size()` returns a `world_delta` (`max - min`).
- `centre()` returns a `world_pos` (`(min + max) * 0.5f`).

### Numeric Example: Bounds and Containment

```cpp
// A room spanning from (100, 50) to (340, 210):
constexpr world_bounds room{
    world_pos{100.0f, 50.0f},
    world_pos{340.0f, 210.0f}
};

// Size is the delta vector:
constexpr world_delta room_size = room.size();
// room_size == {240.0f, 160.0f}

// Center is a location in the world:
constexpr world_pos room_center = room.centre();
// room_center == {220.0f, 130.0f}

// Testing points:
world_pos inside_point{150.0f, 80.0f};
world_pos outside_point{50.0f, 80.0f};

assert(room.contains(inside_point) == true);
assert(room.contains(outside_point) == false);
```

---

## Common Pitfalls

- **Bypassing Strong Types with Raw Floats:** Storing `float x, y` in entity structs eliminates all compile-time protection. Always store `world_pos` for location, `world_velocity` for movement speed, and `world_delta` for frame steps.
- **Assuming Window Pixels Equal Render Pixels:** On standard 1080p monitors with 1:1 window scaling, `window_pos` and `render_pos` may happen to have identical numerical values during development. As soon as the game runs on a 4K display, a Steam Deck, or in a resized window with letterboxing, the coordinates diverge. Always convert via `to_render_coords()`.
- **Dividing by Zero Duration:** In `world_delta / world_seconds`, Neutrino safely returns `world_velocity{}` if `dt <= 0`, preventing `NaN` and `Inf` from contaminating physics state.

---

## Next

- [Sprites](./sprites.md) — pictures in atlases, sprites, and the instances a game plays.
- [The frame](./the-frame.md) — how fixed update substeps drive physics deterministically.
- [Input](./input.md) — how pointer coordinates are packaged in the input snapshot.
