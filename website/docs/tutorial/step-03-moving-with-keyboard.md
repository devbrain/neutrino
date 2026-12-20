---
sidebar_position: 3
title: "Step 3: Moving with the keyboard"
description: Read keyboard input from the input snapshot, handle continuous running versus discrete jump impulses, and flip animated sprites.
---

# Step 3: Moving with the keyboard

In [Step 2: One sprite on screen](./step-02-one-sprite.md), we drew our platformer hero standing on the ground.

In this step, we give the player control:
- Running left and right with **Arrow keys** or **WASD**.
- Jumping with **Space** or **Up**.
- Flipping the sprite visually to face the movement direction.
- Switching between the idle, walk and jump sprites.

By the end of this step, you will have a responsive, playable character running and leaping across the screen.

:::tip[Companion Concept Pages]
For the deep architectural reasoning behind Neutrino's input architecture and simulation loop, see:
- **[Input Concept Page](../concepts/input.md)** — the per-frame snapshot, edges vs. held state, and query matchers
- **[The Frame Concept Page](../concepts/the-frame.md)** — fixed timesteps, accumulator draining, and edge stripping
- **[Sprites Concept Page](../concepts/sprites.md)** — sprite instances, switching them, and flips
:::

---

## What We Are Building

Here is the complete source code for Step 3, located in `tutorials/03_keyboard_movement/main.cc`:

```cpp
#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/image/image_loader.hh>
#include <neutrino/video/image/image_slicer.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/sprite/draw_sprite.hh>
#include <neutrino/video/sprite/sprite.hh>
#include <neutrino/video/sprite/sprite_instance.hh>

#include <neutrino/entry_point.hh>
#include <neutrino/video/color.hh>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

using namespace std::chrono_literals;

namespace {

    // Logical design resolution for our platformer.
    constexpr int logical_width = 640;
    constexpr int logical_height = 360;

    // Window dimensions at startup.
    constexpr int window_width = 1280;
    constexpr int window_height = 720;

    // Ground position where character feet rest.
    constexpr int ground_y = 300;

    // Visual scale factor for pixel-art sprites.
    constexpr float sprite_scale = 2.0f;

    // Half-width of player sprite (16px authored frame * scale = 32px on screen).
    constexpr float player_half_width = 16.0f * sprite_scale;

    // Kinematic movement constants.
    constexpr float run_speed = 180.0f;    // Horizontal speed in pixels per second.
    constexpr float jump_velocity = -420.0f; // Initial upward impulse.
    constexpr float gravity = 980.0f;      // Downward acceleration.

    // Helper to resolve asset paths across build and run environments.
    [[nodiscard]] std::filesystem::path asset_path(const std::string& filename) {
#ifdef NEUTRINO_TUTORIAL_ASSET_DIR
        auto p = std::filesystem::path{NEUTRINO_TUTORIAL_ASSET_DIR} / filename;
        if (std::filesystem::exists(p)) {
            return p;
        }
#endif
        if (std::filesystem::exists("tutorials/assets/" + filename)) {
            return "tutorials/assets/" + filename;
        }
        if (std::filesystem::exists("assets/" + filename)) {
            return "assets/" + filename;
        }
        return filename;
    }

    // =========================================================================
    // The Pictures: load_player_sheet
    // =========================================================================
    // Four 32x32 cells of the sheet: the three of the walk, in its top row, and the jump, the
    // first of the second row. Each is held by its bottom centre, so the feet rest on y.
    constexpr std::size_t walk_0 = 0;
    constexpr std::size_t walk_1 = 1;
    constexpr std::size_t walk_2 = 2;
    constexpr std::size_t jumping = 3;

    [[nodiscard]] neutrino::atlas load_player_sheet() {
        const neutrino::image sheet = neutrino::load_image(asset_path("arcade_platformer.png"));
        const neutrino::rect cells[] = {
            {0, 0, 32, 32}, {32, 0, 32, 32}, {64, 0, 32, 32}, // walk_0 .. walk_2
            {0, 32, 32, 32}                                   // jumping
        };
        return neutrino::atlas::create(
            neutrino::build_atlas(neutrino::slice_image(sheet, cells, neutrino::anchor::bottom_centre)),
            neutrino::atlas_texture_format::rgba);
    }

    // The walk: 0, 1, 2 and 1 again, 100 ms each, over and over.
    [[nodiscard]] neutrino::sprite make_walk(const neutrino::atlas& sheet) {
        neutrino::sprite_builder b;
        b.frame(sheet.address(walk_0), 100ms)
         .frame(sheet.address(walk_1), 100ms)
         .frame(sheet.address(walk_2), 100ms)
         .frame(sheet.address(walk_1), 100ms);
        return std::move(b).build();
    }

    // =========================================================================
    // The Scene: main_scene
    // =========================================================================
    class main_scene final : public neutrino::base_scene {
    public:
        main_scene() = default;

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // The sprite shown moves on by the tick.
            m_player.advance(dt);

            // 1. Exit cleanly on Escape press
            if (in.pressed(neutrino::key::escape)) {
                std::cout << "[Tutorial 03] Escape pressed - exiting\n";
                neutrino::pop_scene();
                return;
            }

            const float dt_sec = dt.count();

            // 2. Read continuous horizontal movement (Held State)
            // We check both Arrow keys and WASD keys.
            const bool move_left = in.held(neutrino::key::left) || in.held(neutrino::key::a);
            const bool move_right = in.held(neutrino::key::right) || in.held(neutrino::key::d);

            if (move_left != move_right) {
                const float dir = move_right ? 1.0f : -1.0f;
                m_player_x += dir * run_speed * dt_sec;
                m_facing_left = move_left;
            }

            // Clamp player within screen horizontal margins
            m_player_x = std::clamp(
                m_player_x, 
                player_half_width, 
                static_cast<float>(logical_width) - player_half_width
            );

            // 3. Read discrete jump impulse (Edge Transition)
            // in.pressed() returns true ONLY on the single frame the key was struck down.
            // If the key is held down continuously, in.pressed() returns false on subsequent ticks.
            const bool jump_pressed = in.pressed(neutrino::key::space) 
                                   || in.pressed(neutrino::key::up) 
                                   || in.pressed(neutrino::key::w);

            if (jump_pressed && m_on_ground) {
                m_player_vy = jump_velocity;
                m_on_ground = false;
                // Assigning a new instance starts a sprite from its beginning.
                m_player = neutrino::sprite_instance{m_jump};
            }

            // 4. Apply vertical integration and gravity when airborne
            if (!m_on_ground) {
                m_player_vy += gravity * dt_sec;
                m_player_y += m_player_vy * dt_sec;

                // Simple ground collision check (Step 4 introduces the real physics engine)
                if (m_player_y >= ground_y) {
                    m_player_y = ground_y;
                    m_player_vy = 0.0f;
                    m_on_ground = true;
                }
            }

            // 5. Choose the sprite from the state. A new instance starts its sprite from the
            // first frame, so it is assigned only when the sprite changes.
            if (m_on_ground) {
                const neutrino::sprite_id wanted = move_left != move_right ? m_walk : m_idle;
                if (m_player.sprite() != wanted) {
                    m_player = neutrino::sprite_instance{wanted};
                }
            }
        }

        void render() override {
            // 1. Draw sky background
            neutrino::draw_rect_fill(
                neutrino::rect{0, 0, logical_width, logical_height},
                neutrino::color{90, 160, 230, 255}
            );

            // 2. Draw ground strip
            constexpr int ground_height = logical_height - ground_y;
            neutrino::draw_rect_fill(
                neutrino::rect{0, ground_y, logical_width, 10},
                neutrino::color{80, 185, 95, 255}
            );
            neutrino::draw_rect_fill(
                neutrino::rect{0, ground_y + 10, logical_width, ground_height - 10},
                neutrino::color{110, 75, 45, 255}
            );

            // 3. Draw keybind instruction banner
            draw_instructions();

            // 4. Draw player sprite with horizontal flipping
            const auto flip = m_facing_left
                ? neutrino::flip_mode::horizontal
                : neutrino::flip_mode::none;

            neutrino::draw_sprite(
                neutrino::render_pos{m_player_x, m_player_y},
                m_player,
                {.scale = sprite_scale, .flip = flip}
            );
        }

    private:
        void draw_instructions() const {
            // Top HUD frame showing active movement controls
            neutrino::draw_rect_fill(neutrino::rect{12, 12, 380, 24}, neutrino::color{0, 0, 0, 160});
            neutrino::draw_rect(neutrino::rect{12, 12, 380, 24}, neutrino::colors::white);

            // Small indicator lamps for active input
            neutrino::draw_rect_fill(
                neutrino::rect{20, 18, 12, 12}, 
                m_facing_left ? neutrino::colors::yellow : neutrino::colors::dark_gray
            );
            neutrino::draw_rect_fill(
                neutrino::rect{36, 18, 12, 12}, 
                !m_facing_left ? neutrino::colors::yellow : neutrino::colors::dark_gray
            );
            neutrino::draw_rect_fill(
                neutrino::rect{56, 18, 12, 12}, 
                !m_on_ground ? neutrino::colors::cyan : neutrino::colors::dark_gray
            );
        }

        // The pictures, the sprites over them, and the one playing: declared in that order, so
        // they are made in it and go in the reverse.
        neutrino::atlas m_sheet = load_player_sheet();
        neutrino::sprite m_idle = neutrino::sprite::create(m_sheet.address(walk_0));
        neutrino::sprite m_walk = make_walk(m_sheet);
        neutrino::sprite m_jump = neutrino::sprite::create(m_sheet.address(jumping), 1, 1000ms,
                                                           neutrino::sprite_loop::once);
        neutrino::sprite_instance m_player{m_idle};

        float m_player_x{120.0f};
        float m_player_y{ground_y};
        float m_player_vy{0.0f};

        bool m_facing_left{false};
        bool m_on_ground{true};
    };

    // =========================================================================
    // The Application: tutorial_app
    // =========================================================================
    class tutorial_app final : public neutrino::application {
    public:
        tutorial_app()
            : neutrino::application(make_config()) {
        }

    protected:
        std::unique_ptr<neutrino::base_scene> create_initial_scene() override {
            return std::make_unique<main_scene>();
        }

    private:
        static neutrino::application_config make_config() {
            neutrino::application_config cfg;
            cfg.title = "Neutrino Tutorial 03 - Moving with the Keyboard";
            cfg.width = window_width;
            cfg.height = window_height;
            cfg.flags = neutrino::window_flags::resizable;

            cfg.logical_size = neutrino::dim{logical_width, logical_height};
            cfg.scale = neutrino::scale_mode::letterbox;

            return cfg;
        }
    };

} // namespace

NEUTRINO_MAIN(tutorial_app)
```

---

## 1. The Per-Frame Input Snapshot

In many game tutorials, input is read by querying a global keyboard state:
```cpp
// ANTI-PATTERN: Global unsynchronized polling
if (SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_SPACE]) {
    jump();
}
```

Use the read-only **[`input_snapshot`](pathname:///api/)** passed to `fixed_update()` instead.
Polling SDL as above bypasses scene input isolation and substep edge stripping, which is why it
is the anti-pattern; the snapshot carries all a scene needs:

```cpp
void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
    // Read scancode, mouse, and gamepad state from `in`.
}
```

### Why a snapshot?

1. **Consistent input within a frame:** Substeps use state from the same frame snapshot.
   Only the first receives edges and wheel movement; later substeps receive `without_edges()`.
2. **Testability:** Synthetic snapshots can drive movement and physics tests without an OS
   window. Scancode, mouse, and gamepad queries use stored state; keycode queries additionally
   consult SDL's current keyboard-layout mapping.
3. **Replay support:** Recorded snapshots or resolved actions can be part of a replay system.
   Identical results also require the same initial state, simulation-step sequence, randomness,
   other external inputs, and deterministic simulation behavior. Snapshots alone do not
   guarantee byte-for-byte replays.

Every application runs this scheduler. Simplex instead delivers the snapshot to `on_update()`
once per frame, with the frame's elapsed time.
See [where input is delivered](../concepts/input.md#where-input-is-delivered).

---

## 2. Edges vs. Held State

The input snapshot answers two fundamentally different questions:
1. **Held State (`in.held(...)`):** Is this key currently down right now?
2. **Edge Transition (`in.pressed(...)` / `in.released(...)`):** Did this key transition state in this specific frame?

```mermaid
flowchart TD
    subgraph Stream ["Input Key Timeline"]
        T0["Tick 0: Key UP"] --> T1["Tick 1: Key PRESSED (Down transition)"]
        T1 --> T2["Tick 2: Key HELD DOWN"]
        T2 --> T3["Tick 3: Key HELD DOWN"]
        T3 --> T4["Tick 4: Key RELEASED (Up transition)"]
    end

    subgraph Queries ["Query Results"]
        Q1["Tick 1:<br/>held() == true<br/><b>pressed() == true (Rising Edge)</b>"]
        Q2["Tick 2:<br/>held() == true<br/><b>pressed() == false</b>"]
        Q3["Tick 3:<br/>held() == true<br/><b>pressed() == false</b>"]
        Q4["Tick 4:<br/>held() == false<br/><b>released() == true (Falling Edge)</b>"]
    end

    T1 -.-> Q1
    T2 -.-> Q2
    T3 -.-> Q3
    T4 -.-> Q4
```

### When to use `held()`: Continuous Movement
Horizontal running is a continuous process. As long as the player holds `D` or `Right`, the character moves forward every tick:

```cpp
const bool move_left = in.held(neutrino::key::left) || in.held(neutrino::key::a);
const bool move_right = in.held(neutrino::key::right) || in.held(neutrino::key::d);

if (move_left != move_right) {
    const float dir = move_right ? 1.0f : -1.0f;
    m_player_x += dir * run_speed * dt_sec;
    m_facing_left = move_left;
}
```

### When to use `pressed()`: Discrete Impulses
Jumping is an impulse event. If we used `in.held()` for jumping, holding the Spacebar would cause the character to continuously jump the exact microsecond their feet touched the grass.

Using `in.pressed()` makes a delivered press trigger **at most one jump**. A press while
airborne is ignored by this example's `m_on_ground` check:

```cpp
const bool jump_pressed = in.pressed(neutrino::key::space) 
                       || in.pressed(neutrino::key::up) 
                       || in.pressed(neutrino::key::w);

if (jump_pressed && m_on_ground) {
    m_player_vy = jump_velocity;
    m_on_ground = false;
    // Assigning a new instance starts a sprite from its beginning.
    m_player = neutrino::sprite_instance{m_jump};
}
```

---

## 3. Substep Edge Stripping

A critical feature of Neutrino's frame loop is how it handles multiple fixed-update substeps.

With the tutorial's default 120 Hz simulation, a frame accruing two full ticks (about
16.7 ms) runs **two** fixed substeps of about 8.33 ms each:

```mermaid
flowchart TD
    FrameBegin(["Frame Begins (Time debt = 2 ticks, about 16.7ms)"]) --> Substep1["Substep 1 (dt = about 8.33ms):<br/>fixed_update(period, in)<br/><b>Edges and wheel movement available</b>"]
    Substep1 --> Substep2["Substep 2 (dt = about 8.33ms):<br/>fixed_update(period, in.without_edges())<br/><b>Edges and wheel movement cleared</b>"]
    Substep2 --> Render(["render()"])
```

1. **Substep 1** runs with the complete snapshot. If the user tapped Space, `in.pressed(space)` is `true`. The player launches into the air.
2. **Substep 2** runs with `in.without_edges()`. The key is still `held()`, but its `pressed()` edge has been stripped.

:::note[Why edge stripping matters]
Without edge stripping, a one-shot action could run again in each substep. The jump code here
also checks `m_on_ground`, which prevents a second airborne jump, but other actions such as
firing a projectile need the edge to be delivered only once. The supplied snapshot is the only
input source a scene needs, and it already carries this filtering.
:::

A display faster than the simulation also has frames that run **no** substep. Their edges
are kept for the next substep that runs, so a tap of Space in such a frame still jumps; see
[Input](../concepts/input.md#input-across-simulation-substeps).

---

## 4. Facing Direction & Visual Flipping

Instead of drawing the character twice, once facing each way, we draw the right-facing pictures and mirror them at draw time.

In `main_scene::render()`:
```cpp
const auto flip = m_facing_left
    ? neutrino::flip_mode::horizontal
    : neutrino::flip_mode::none;

neutrino::draw_sprite(
    neutrino::render_pos{m_player_x, m_player_y},
    m_player,
    {.scale = sprite_scale, .flip = flip}
);
```

`flip` is one of the `quad_params` fields, beside `scale`. A flipped picture swings round its pivot, and the pivot here is the bottom centre of the 32px picture: the character turns about its central vertical axis, and its feet stay on the same spot of the ground.

The position is passed as a `neutrino::render_pos` because `m_player_x` and `m_player_y` are floats: the fractional part reaches the renderer instead of being truncated to a whole pixel, so slow movement stays smooth when the 640×360 canvas is scaled up to a larger window. (Pixel-art games that want every sprite on a whole logical pixel opt into `pixel_snap::logical`; see [Drawing](../concepts/drawing.md#float-coordinates--pixel-snapping).)

---

## 5. Switching Sprites: Assignment

The character has three sprites over one atlas:

```cpp
neutrino::atlas m_sheet = load_player_sheet();
neutrino::sprite m_idle = neutrino::sprite::create(m_sheet.address(walk_0));
neutrino::sprite m_walk = make_walk(m_sheet);
neutrino::sprite m_jump = neutrino::sprite::create(m_sheet.address(jumping), 1, 1000ms,
                                                   neutrino::sprite_loop::once);
neutrino::sprite_instance m_player{m_idle};
```

The idle is a still, the first picture of the walk. The jump is one picture shown for a second, once. The atlas this time is cut with `slice_image`, from the four rectangles listed in `load_player_sheet()`: the three cells of the walk and the jump's cell in the second row.

There is no "switch" or "restart" call. An instance is a value, so changing what the character plays is **assignment**:

- `m_player = neutrino::sprite_instance{m_jump};` starts the jump from its first frame, each time the key is pressed on the ground.
- A new instance always starts from the beginning, so the walk is assigned only when the sprite **changes**. Assigning it every tick would keep it on its first frame:

```cpp
// 5. Choose the sprite from the state. A new instance starts its sprite from the
// first frame, so it is assigned only when the sprite changes.
if (m_on_ground) {
    const neutrino::sprite_id wanted = move_left != move_right ? m_walk : m_idle;
    if (m_player.sprite() != wanted) {
        m_player = neutrino::sprite_instance{wanted};
    }
}
```

`m_player.sprite()` is the `sprite_id` of what the instance plays; a `sprite` converts to its id, so the two compare. To keep the time when switching between two sprites of the same length, pass it on: `sprite_instance{m_walk, m_player.elapsed()}`.

---

## Running the Executable

Build and run the Step 3 tutorial executable:

```bash
cmake --build build --target neutrino_tutorial_03_keyboard_movement
./build/bin/neutrino_tutorial_03_keyboard_movement
```

### Controls:
- **Left / Right** or **A / D**: Run left and right.
- **Space** or **Up** or **W**: Jump into the air.
- **Escape**: Exit the game cleanly.
