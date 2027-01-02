---
sidebar_position: 1
title: "Part 1: Primitives & UI"
description: Build a player HUD, status gauges and diagnostic physics overlays with immediate-mode drawing.
---

# Part 1: Primitives & UI

In this part you use Neutrino's immediate-mode primitives ([`<neutrino/video/painter/primitives.hh>`](pathname:///api/), also part of the umbrella `<neutrino/video/painter.hh>`) to draw:

1. **A player status HUD:** health and stamina gauges with a tray, a fill and a border, and a health bar that pulses when it runs low.
2. **Diagnostic physics gizmos:** a bounding box outline, a centre marker and a velocity arrow.
3. **Line styles:** plain, anti-aliased, thick, dashed and dotted lines, an arrow and a cross.
4. **A proximity sensor:** a circular zone that changes colour when an actor enters it.

The full source is `tutorials/drawing/01_primitives_and_ui.cc`. The reference for everything here is the [Shapes and lines](../../concepts/drawing/shapes-and-lines.md) concept page, with the [Painter](../../concepts/drawing/painter.md) page for the state and coordinates.

---

## Why immediate mode for UI and gizmos?

A HUD and debug shapes change every frame: a gauge follows the player's health, a velocity arrow exists for exactly one frame. Building retained objects for them would mean allocating, updating and destroying them.

Neutrino's primitives are free functions that draw **in call order** onto the bound target, the scene's picture here. The same calls draw into a layer, a render texture ([part 4](./04-render-textures.md)), or a [canvas](../../concepts/drawing/canvas.md) bound with `WITH_TARGET(canvas)`, a picture whose pixels are on the CPU. Nothing is kept between calls, so there is nothing to create or destroy: a shape drawn this frame is gone the next unless you draw it again.

```mermaid
flowchart LR
    Scene["primitives_demo_scene::render()"] --> Showcase["render_line_showcase()"]
    Scene --> Gizmos["sensor, box, cross, arrow"]
    Scene --> HUD["draw_hud()"]

    Showcase -->|"draw_line(), draw_line_aa(), ..."| Target["The bound target"]
    Gizmos -->|"draw_circle_fill(), draw_rect(), draw_arrow()"| Target
    HUD -->|"draw_rect_fill(), draw_rect()"| Target
```

---

## Step 1: The health and stamina HUD

The gauges sit at the top left of the 640 × 360 render canvas. Each has three parts, drawn back to front:

1. **A tray:** a dark, slightly translucent rectangle, so the bar stays visible over bright backgrounds.
2. **The fill:** a coloured rectangle whose width follows the value, inset by 2 pixels.
3. **A border:** a 1-pixel light grey outline.

```cpp
void draw_gauge(int x, int y, int width, int height,
                float current, float maximum,
                const neutrino::color& fill_color) {
    const float fraction = std::clamp(maximum > 0.0f ? current / maximum : 0.0f, 0.0f, 1.0f);
    const int fill_width = static_cast<int>(fraction * (width - 4));

    // 1. Dark background tray
    neutrino::draw_rect_fill(neutrino::rect{x, y, width, height}, neutrino::color{25, 25, 25, 220});

    // 2. Value fill with inner padding
    if (fill_width > 0) {
        neutrino::draw_rect_fill(
            neutrino::rect{x + 2, y + 2, fill_width, height - 4},
            fill_color
        );
    }

    // 3. Outer border
    neutrino::draw_rect(neutrino::rect{x, y, width, height}, neutrino::color{200, 200, 200, 255});
}
```

The fraction is clamped, so a value above the maximum or below zero never draws past the tray. The tray's alpha of 220 shows because draws blend by default (`blend_mode::blend`).

### A pulsing low-health warning

When health drops below a quarter, the health bar's fill colour pulses between bright and dark red. The pulse is a sine of the elapsed time, moved into 0–1:

```cpp
void draw_hud(float health, float max_health, float stamina, float max_stamina, float total_time_sec) {
    neutrino::color health_color = neutrino::color{46, 204, 113, 255};

    if (health / max_health < 0.25f) {
        const float pulse = (std::sin(total_time_sec * 8.0f) + 1.0f) * 0.5f;
        health_color = neutrino::color{
            static_cast<uint8_t>(200 + pulse * 55),
            static_cast<uint8_t>(40 * (1.0f - pulse)),
            static_cast<uint8_t>(40 * (1.0f - pulse)),
            255
        };
    }

    draw_gauge(16, 16, 180, 18, health, max_health, health_color);
    draw_gauge(16, 38, 140, 12, stamina, max_stamina, neutrino::color{52, 152, 219, 255});
}
```

The stamina bar below it is narrower and blue.

---

## Step 2: Diagnostic gizmos

While developing, you often want to see what the physics or the AI is doing. Three primitives cover most of it.

### Velocity vectors (`draw_arrow`)

`draw_arrow` takes the start and end points, the head's length in pixels, the head's half-angle in degrees, the stroke width and a colour. The velocity is scaled by a quarter so the arrow stays on screen:

```cpp
void draw_velocity_vector(neutrino::render_pos actor_pos, float vx, float vy) {
    const neutrino::render_pos arrow_end{
        actor_pos.x + vx * 0.25f,
        actor_pos.y + vy * 0.25f
    };

    neutrino::draw_arrow(
        actor_pos,
        arrow_end,
        /* head_size = */ 8.0f,
        /* head_angle = */ 30.0f,
        /* thickness = */ 1.5f,
        neutrino::colors::orange
    );
}
```

The actor's position is a `render_pos`, so the float overloads are used and the arrow follows the actor at fractional positions.

### Bounding box and centre marker (`draw_rect`, `draw_cross`)

```cpp
// 4. Actor bounding box and center cross
neutrino::draw_rect(neutrino::render_rect{m_actor_pos.x - 16.0f, m_actor_pos.y - 16.0f, 32.0f, 32.0f},
                    neutrino::colors::yellow);
neutrino::draw_cross(m_actor_pos, 5.0f, 1.0f, neutrino::colors::white);
```

`draw_cross` draws an X: two diagonals spanning a square `size` pixels wide, centred on the point, with the stroke width. The box is a `render_rect`, the float form of `rect`: spell the float types out, because a braced `{x, y, w, h}` selects the integer overload.

A third set of overloads takes a `world_pos`, and a rectangle as a `world_bounds`: those draw through the scene's camera, as sprites do, and their lengths scale with its zoom. [Part 3](./03-camera-and-parallax.md) sets up a camera; [the camera](../../concepts/drawing/camera.md#world-positions-and-screen-positions) page has the rules.

---

## Step 3: Line styles

The panel on the left shows each line primitive once:

| Function | What it draws |
|---|---|
| [`draw_line`](pathname:///api/) | A 1-pixel line |
| [`draw_line_aa`](pathname:///api/) | An anti-aliased line; it blends its edge pixels itself |
| [`draw_line_thick`](pathname:///api/) | A line of a given width in pixels |
| [`draw_line_dashed`](pathname:///api/) | Dashes of a given length separated by gaps |
| [`draw_line_dotted`](pathname:///api/) | Dots a given spacing apart |

```cpp
void render_line_showcase() {
    // Panel background
    neutrino::draw_rect_fill(neutrino::rect{16, 68, 240, 276}, neutrino::color{28, 34, 48, 200});
    neutrino::draw_rect(neutrino::rect{16, 68, 240, 276}, neutrino::color{60, 70, 95, 255});

    // Standard line
    neutrino::draw_line(neutrino::point{30, 100}, neutrino::point{230, 100}, neutrino::colors::gray);

    // Anti-aliased diagonal line
    neutrino::draw_line_aa(neutrino::point{30, 130}, neutrino::point{230, 160}, neutrino::colors::light_blue);

    // Thick line (4px stroke)
    neutrino::draw_line_thick(neutrino::point{30, 190}, neutrino::point{230, 190}, 4.0f, neutrino::colors::coral);

    // Dashed line (10px mark, 5px gap)
    neutrino::draw_line_dashed(neutrino::point{30, 230}, neutrino::point{230, 230}, 10, 5, neutrino::colors::yellow);

    // Dotted line (dots spaced every 8px)
    neutrino::draw_line_dotted(neutrino::point{30, 270}, neutrino::point{230, 270}, 8, neutrino::colors::white);

    // Arrow primitive
    neutrino::draw_arrow(neutrino::point{30, 310}, neutrino::point{130, 310}, 8, 30.0f, 1.5f, neutrino::colors::lime_green);
    neutrino::draw_cross(neutrino::point{180, 310}, 6, 1.5f, neutrino::colors::cyan);
}
```

`draw_line`, `draw_line_thick`, `draw_arrow` and `draw_cross` also follow the scene's line style, solid unless `set_line_style()` says otherwise; `draw_line_dashed` and `draw_line_dotted` carry their own pattern. For lines wider than a pixel with gradients, rounded ends and corners, see [part 13](./13-lines-curves-and-fills.md).

---

## Step 4: A proximity sensor

`draw_circle` draws a circle's outline and `draw_circle_fill` a filled disc. The sensor uses both, translucent blue while the actor is outside and red once it is inside:

```cpp
void draw_detection_radius(neutrino::render_pos center, float radius, bool player_detected) {
    const neutrino::color fill_color = player_detected
        ? neutrino::color{231, 76, 60, 60}
        : neutrino::color{52, 152, 219, 40};

    const neutrino::color border_color = player_detected
        ? neutrino::color{231, 76, 60, 200}
        : neutrino::color{52, 152, 219, 180};

    neutrino::draw_circle_fill(center, radius, fill_color);
    neutrino::draw_circle(center, radius, border_color);
}
```

The circle rasterizer works in whole pixels, so the circle calls round their centre and radius, whatever the `pixel_snap` policy.

---

## Step 5: The scene

The scene moves an actor round the sensor in `fixed_update()` and draws everything in `render()`, back to front: the background, the line panel, the sensor, a dashed line from the sensor's centre to the actor, the actor's box, cross and arrow, and the HUD last, over all of it.

```cpp
class primitives_demo_scene final : public neutrino::base_scene {
public:
    void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
        if (in.pressed(neutrino::key::escape)) {
            neutrino::pop_scene();
            return;
        }

        m_elapsed_sec += dt.count();

        // Simulate fluctuating health & stamina
        m_health = 50.0f + 45.0f * std::sin(m_elapsed_sec * 0.8f);
        m_stamina = 75.0f + 25.0f * std::cos(m_elapsed_sec * 1.5f);

        // Orbit moving actor around sensor center
        m_actor_pos.x = 420.0f + 80.0f * std::cos(m_elapsed_sec * 2.0f);
        m_actor_pos.y = 180.0f + 50.0f * std::sin(m_elapsed_sec * 2.0f);

        m_actor_vel_x = -160.0f * std::sin(m_elapsed_sec * 2.0f);
        m_actor_vel_y =  100.0f * std::cos(m_elapsed_sec * 2.0f);
    }

    void render() override {
        // Dark navy background
        neutrino::draw_rect_fill(neutrino::rect{0, 0, logical_width, logical_height}, neutrino::color{20, 24, 34, 255});

        // 1. Line styles showcase panel on the left
        render_line_showcase();

        // 2. Interactive proximity sensor on the right
        const neutrino::render_pos sensor_center{420.0f, 180.0f};
        constexpr float sensor_radius = 90.0f;
        const bool in_range = std::hypot(m_actor_pos.x - sensor_center.x, m_actor_pos.y - sensor_center.y) < sensor_radius;

        draw_detection_radius(sensor_center, sensor_radius, in_range);

        // 3. Trajectory line (dashed)
        neutrino::draw_line_dashed(sensor_center, m_actor_pos, 8.0f, 4.0f, neutrino::colors::dark_gray);

        // 4. Actor bounding box and center cross
        neutrino::draw_rect(neutrino::render_rect{m_actor_pos.x - 16.0f, m_actor_pos.y - 16.0f, 32.0f, 32.0f},
                            neutrino::colors::yellow);
        neutrino::draw_cross(m_actor_pos, 5.0f, 1.0f, neutrino::colors::white);

        // 5. Actor velocity vector arrow
        draw_velocity_vector(m_actor_pos, m_actor_vel_x, m_actor_vel_y);

        // 6. Player status HUD at top-left
        draw_hud(m_health, 100.0f, m_stamina, 100.0f, m_elapsed_sec);
    }

private:
    void render_line_showcase() {
        // ...
    }

    float m_elapsed_sec = 0.0f;
    float m_health = 100.0f;
    float m_stamina = 100.0f;
    neutrino::render_pos m_actor_pos{420.0f, 180.0f};
    float m_actor_vel_x = 0.0f;
    float m_actor_vel_y = 0.0f;
};
```

The velocity is the derivative of the orbit, so the arrow always points along the actor's path.

The part has no application of its own: it runs in the launcher, and the file ends by putting its card among the launcher's cards. `tutorials::registration` comes from the launcher's header `<tutorials.hh>`, not from the engine:

```cpp
const tutorials::registration card{{
    .part = 1,
    .title = "Primitives & UI",
    .summary = "A health HUD, gizmos and line styles, drawn with primitives",
    .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <primitives_demo_scene>(); }}};
```

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 1
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 1` opens this part at once, and Escape goes back to the launcher's cards.

What you see:

- **Left panel:** the five line primitives, an arrow and a cross.
- **Right:** the proximity sensor, which turns red while the orbiting actor is inside it, with the actor's box, centre cross and velocity arrow, and a dashed line from the sensor's centre to the actor.
- **Top left:** the health and stamina gauges; the health bar pulses red when it drops below a quarter.

| Key | Action |
|---|---|
| Escape | Back to the cards |

---

## Good practice

:::tip[A trailing colour is for one call]
Overloads that take a trailing `neutrino::color`, such as `draw_rect(r, color)`, draw with that colour for that call only, and the scene's draw colour stays as it was. Overloads without one draw in the draw colour set with `set_draw_color()`. Passing the colour keeps helper functions from changing each other's colours.
:::

:::caution[Each call is a draw]
Primitives are not batched: every call reaches the renderer on its own. Hundreds of boxes and lines per frame are cheap. A large picture that does not change, such as a 200 × 200 tile map drawn tile by tile with `draw_rect_fill()`, is better drawn once into a render texture and drawn from there each frame: see [Part 4: Offscreen Render Textures](./04-render-textures.md).
:::

---

## Summary

- The primitives draw in call order; what is drawn later covers what was drawn before.
- Integer `point` / `rect` overloads draw at whole pixels; `render_pos` / `render_rect` overloads draw at fractions; `world_pos` / `world_bounds` overloads go through the scene's camera.
- The bound target can be the scene's picture, a layer, a render texture or a canvas: the calls are the same.
- Translucent colours show because draws blend by default.
- A trailing colour applies to one call; the draw colour is the scene's painter state.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to **[Part 2: Drawing Order](./02-drawing-order.md)**, where call order alone is not enough.
