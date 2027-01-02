---
sidebar_position: 1
title: "Step 1: A window and an empty scene"
description: Start building a 2D platformer by creating a window, configuring presentation scaling, and implementing your first scene.
---

# Step 1: A window and an empty scene

In this first step, we create the platformer executable from scratch: an opening window, a fixed simulation loop, and an active scene on the stack.

By the end of this step, you will have a running window showing a letterboxed design canvas, an active scene receiving simulation ticks, and a clean shutdown path on <kbd>Escape</kbd>.

:::tip[Concept pages]
This tutorial is the fast, hands-on path through the engine. For in-depth design rationale and edge cases, see:

- [The frame](../concepts/the-frame.md) — simulation vs. presentation, the accumulator, and fixed-timestep guarantees
- [Scenes](../concepts/scenes.md) — the scene stack, opaque vs. overlay, and lifecycle transitions

:::

---

## What we are building

Every game in Neutrino consists of two primary constructs:

1. **The Application (`neutrino::application`)**: owns the OS window, renderer context, display pacing, input sampling, and the scene stack.
2. **The Scene (`neutrino::base_scene`)**: represents a screen or mode of your game (gameplay, pause overlay, title screen). Scenes live on a stack managed by the engine.

Here is the complete source code for Step 1, located in `tutorials/01_window_and_scene/main.cc`:

```cpp
#include <neutrino/application.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter/primitives.hh>

#include <neutrino/entry_point.hh>
#include <neutrino/video/color.hh>

#include <iostream>
#include <memory>

namespace {

    // Logical design resolution for our platformer.
    // The game logic and drawing always operate in this coordinate space (640x360),
    // regardless of actual window size or display scaling.
    constexpr int logical_width = 640;
    constexpr int logical_height = 360;

    // Window dimensions at startup.
    constexpr int window_width = 1280;
    constexpr int window_height = 720;

    // =========================================================================
    // The Scene: main_scene
    // =========================================================================
    // A scene represents a single screen or gameplay state in Neutrino.
    // Scenes live on a stack managed by the engine.
    class main_scene final : public neutrino::base_scene {
    public:
        main_scene() = default;

        // --- Lifecycle hooks ---

        // Called once when this scene is pushed onto the stack and becomes active.
        void on_enter() override {
            std::cout << "[Tutorial 01] main_scene::on_enter() - scene activated\n";
        }

        // Called once when this scene is popped from the stack during transition or shutdown.
        void on_exit() override {
            std::cout << "[Tutorial 01] main_scene::on_exit() - scene closing\n";
        }

        // Called when the scene becomes active or when the render space changes.
        // In logical presentation mode, the render space is constant (logical_width x logical_height).
        void on_resize(neutrino::dim size) override {
            std::cout << "[Tutorial 01] main_scene::on_resize() - size: "
                      << size.width << "x" << size.height << "\n";
        }

        // --- Pure virtual members required by base_scene ---

        // Fixed-timestep simulation update.
        // Runs 0..N times per frame with a CONSTANT dt (by default 1/120s = 8.33ms),
        // decoupled from the display refresh rate. This ensures physics and logic
        // behave identically across 60Hz, 144Hz, or variable-rate monitors.
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            m_sim_ticks++;
            m_sim_time += dt.count();

            // Press Escape to pop the scene and cleanly exit the application.
            if (in.pressed(neutrino::key::escape)) {
                std::cout << "[Tutorial 01] Escape pressed - popping scene to exit\n";
                neutrino::pop_scene();
            }
        }

        // Render the scene.
        // Called once per displayed frame after fixed_update substeps have run.
        // Drawing commands take coordinates in the logical design resolution (640x360).
        void render() override {
            // Draw a calm sky-blue background across the logical screen.
            neutrino::draw_rect_fill(
                neutrino::rect{0, 0, logical_width, logical_height},
                neutrino::color{90, 160, 230, 255}
            );

            // Draw a placeholder ground strip where our platformer level will be built in later steps.
            constexpr int ground_y = 300;
            constexpr int ground_height = logical_height - ground_y;

            // Green grass layer
            neutrino::draw_rect_fill(
                neutrino::rect{0, ground_y, logical_width, 10},
                neutrino::color{80, 185, 95, 255}
            );

            // Earth / dirt layer
            neutrino::draw_rect_fill(
                neutrino::rect{0, ground_y + 10, logical_width, ground_height - 10},
                neutrino::color{110, 75, 45, 255}
            );
        }

        // fixed_update and render are the only hooks a scene must write. base_scene
        // provides the rest, and both defaults suit this scene:
        //   handle_event(ev)  - discrete one-shot SDL events (window focus, text input).
        //                       Default: ignore. Continuous input belongs in fixed_update.
        //   flags()           - what this scene does to the scenes beneath it.
        //                       Default: hides_below | pauses_below, so scenes underneath
        //                       are neither drawn nor updated. A pause menu returns
        //                       pauses_below; a busy spinner returns none.

    private:
        uint64_t m_sim_ticks{0};
        float m_sim_time{0.0f};
    };

    // =========================================================================
    // The Application: tutorial_app
    // =========================================================================
    // The application owns the window, renderer, main loop, and scene stack.
    class tutorial_app final : public neutrino::application {
    public:
        tutorial_app()
            : neutrino::application(make_config()) {
        }

    protected:
        // Provide the first scene pushed to the scene stack at startup.
        std::unique_ptr<neutrino::base_scene> create_initial_scene() override {
            return std::make_unique<main_scene>();
        }

    private:
        // Configure initial window size, logical resolution, and presentation mode.
        static neutrino::application_config make_config() {
            neutrino::application_config cfg;
            cfg.title = "Neutrino Tutorial 01: Window and Scene";
            cfg.width = window_width;
            cfg.height = window_height;
            cfg.flags = neutrino::window_flags::resizable;

            // Set fixed 640x360 design resolution with letterbox scaling.
            // When the user resizes the window, the 16:9 canvas scales cleanly with black bars.
            cfg.logical_size = neutrino::dim{logical_width, logical_height};
            cfg.scale = neutrino::scale_mode::letterbox;

            // Frame pacing defaults:
            // - cfg.target_fps = 60
            // - cfg.vsync = 1
            // - cfg.fixed.period = 1/120s (simulation tick)
            // - cfg.fixed.max_substeps = 5 (stall guard)
            // - cfg.fixed.max_frame = 0.25s (pause/drag clamp)

            return cfg;
        }
    };

} // namespace

// NEUTRINO_MAIN defines SDL's application callbacks for one tutorial_app instance; SDL's main
// header, included by <neutrino/entry_point.hh>, makes them the platform entry point.
NEUTRINO_MAIN(tutorial_app)
```

---

## Anatomy of the program

Let's dissect each part to understand why it is structured this way.

### 1. Window and presentation configuration

Neutrino passes an `application_config` struct to the `application` base constructor:

```cpp
neutrino::application_config cfg;
cfg.title = "Neutrino Tutorial 01: Window and Scene";
cfg.width = window_width;
cfg.height = window_height;
cfg.flags = neutrino::window_flags::resizable;

// Set fixed 640x360 design resolution with letterbox scaling.
// When the user resizes the window, the 16:9 canvas scales cleanly with black bars.
cfg.logical_size = neutrino::dim{logical_width, logical_height};
cfg.scale = neutrino::scale_mode::letterbox;
```

`window_width` and `window_height` are 1280 and 720 window points; `logical_width` and
`logical_height` are the 640 × 360 canvas the game draws in. The window's size, title and
fullscreen state can also change while the game runs; see
[the window and the mouse pointer](../concepts/window-and-pointer.md).

#### Reflow vs. Logical presentation

There are two fundamental ways 2D games handle arbitrary display sizes:
- **Reflow mode** (default when `logical_size` is unset): The scene renders directly at native window pixels. When the window gets larger, you see more of the world. This is common in desktop applications and strategy games.
- **Logical presentation mode** (when `logical_size` is set): You pick a fixed virtual canvas (here, `640x360` — a standard 16:9 widescreen pixel-art resolution). All game positioning and drawing are expressed in this coordinate system. The engine automatically scales the virtual canvas to fit the window using `scale_mode::letterbox` (or `integer_scale`), adding crisp pillarboxes or letterboxes as needed.

### 2. The scene interface

`neutrino::base_scene` has two pure virtual methods, so every scene writes these:

| Method | Role |
|---|---|
| `fixed_update(dt, in)` | Fixed-timestep simulation logic. Physics, motion, and continuous input live here. |
| `render()` | Presentation rendering. Draws the current state. |

Two more hooks have defaults that suit most scenes, so this one doesn't override them:

| Method | Default | Role |
|---|---|---|
| `handle_event(ev)` | ignore | Discrete event dispatch (e.g. text entry, window events). |
| `flags()` | `hides_below \| pauses_below` | What this scene does to the scenes below it: a full screen hides them and pauses them. Overlays such as pause menus override it — `pauses_below` alone keeps the game visible but stopped. See [Scenes](../concepts/scenes.md). |

#### Why `fixed_update` receives a constant `dt`

Notice that `fixed_update` does not receive real frame deltas. In Neutrino, the simulation runs at a fixed frequency (default `120 Hz`, or `1/120 s ≈ 8.33 ms` per tick).

At a steady 60 Hz display rate, the default scheduler runs about two substeps per frame.
Longer frames can run catch-up ticks, within the configured cap. Fixed steps keep the integration
interval consistent; reproducibility also depends on the initial state, input sequence,
randomness, and numerical behavior. Fixed timing alone does not guarantee identical results
across machines. Input edges go only to the first substep, and a frame that runs no substep
keeps them for the next one that runs; see [Input](../concepts/input.md#input-across-simulation-substeps).

### 3. Transitions and quitting

```cpp
// Press Escape to pop the scene and cleanly exit the application.
if (in.pressed(neutrino::key::escape)) {
    std::cout << "[Tutorial 01] Escape pressed - popping scene to exit\n";
    neutrino::pop_scene();
}
```

The scene stack is manipulated through free functions like `neutrino::push_scene()` and `neutrino::pop_scene()`.

These calls do not mutate the stack immediately inline; they post an event to the SDL queue to take effect cleanly at the start of the next cycle. When `pop_scene()` pops the last active scene from the stack, the engine notices the empty stack and initiates a graceful application shutdown.

### 4. Application entry point

```cpp
NEUTRINO_MAIN(tutorial_app)
```

A neutrino program runs through SDL3's four application callbacks (`SDL_AppInit`, `SDL_AppIterate`, `SDL_AppEvent`, `SDL_AppQuit`) instead of a `main` of its own. `NEUTRINO_MAIN` defines them for one static instance of `tutorial_app`, and SDL's main header, which `<neutrino/entry_point.hh>` includes, makes them the program's entry point on every platform SDL runs on. Include `<neutrino/entry_point.hh>` and write `NEUTRINO_MAIN` in exactly one source file of the program.

---

## Building and running

To build the tutorial from the project root:

```bash
cmake --build build --target neutrino_tutorial_01_window_and_scene -j
```

Then run the executable:

```bash
./build/bin/neutrino_tutorial_01_window_and_scene
```

You should see an 1280x720 window presenting a 640x360 canvas with a blue sky and green ground strip. Resizing the window preserves the 16:9 aspect ratio with black bars. Pressing <kbd>Escape</kbd> exits cleanly.

---

## Next step

In **[Step 2: One sprite on screen](./step-02-one-sprite.md)**, we cut the character's pictures from a sprite sheet into an atlas, describe its sprites, and draw it standing on the ground.
