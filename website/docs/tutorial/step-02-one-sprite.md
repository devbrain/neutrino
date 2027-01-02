---
sidebar_position: 2
title: "Step 2: One sprite on screen"
description: Cut a character's pictures from a sprite sheet into an atlas, describe its sprites, and draw it standing on the ground.
---

# Step 2: One sprite on screen

In [Step 1: A window and an empty scene](./step-01-window-and-scene.md), we created our platformer application with a sky-blue background and a ground strip.

In this step, we bring our platformer character into the world: loading the sprite sheet, cutting the character's pictures out of it, describing its sprites, and drawing it standing on the ground.

By the end of this step, you will have the character standing on the grass, with a walk ready for the controls of Step 3.

:::tip[Concept pages]
For the reasoning behind Neutrino's sprite system and coordinate spaces, see:

- [Sprites](../concepts/sprites.md) — pictures in atlases (`atlas`), sprites (`sprite`), and the instances a game plays (`sprite_instance`)
- [Coordinate spaces](../concepts/coordinate-spaces.md) — logical render coordinates

:::

---

## What we are building

In Neutrino, drawing an animated character involves four constructs, each with one job:

1. **Pictures (`image_bank`)**: the character's frames cut out of the sheet on the CPU, each with a **pivot**, the point it is held by when drawn.
2. **The atlas (`atlas`)**: the pictures packed onto a page and uploaded to the GPU. It owns the texture; `address(i)` names picture `i`.
3. **Sprites (`sprite`)**: which pictures to show, and for how long each. A sprite holds addresses, not pixels.
4. **An instance (`sprite_instance`)**: a sprite playing. The scene advances it in `fixed_update`, and `draw_sprite` draws its current frame.

Here is the complete source code for Step 2, located in `tutorials/02_one_sprite/main.cc`:

```cpp
#include <neutrino/application.hh>
#include <neutrino/input/keys.hh>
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
#include <neutrino/program_folder.hh>
#include <neutrino/video/color.hh>

#include <chrono>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

using namespace std::chrono_literals;

namespace {

    // Logical design resolution for our platformer.
    // Operating in 640x360 coordinates decoupled from physical monitor resolution.
    constexpr int logical_width = 640;
    constexpr int logical_height = 360;

    // Window dimensions at startup.
    constexpr int window_width = 1280;
    constexpr int window_height = 720;

    // Visual scale factor for pixel-art sprites.
    constexpr float sprite_scale = 2.0f;

    // The build copies the tutorials' assets beside the program, into assets/
    // (tutorials/CMakeLists.txt), so they are found wherever the program runs from.
    [[nodiscard]] std::filesystem::path asset_path(const std::string& filename) {
        return neutrino::program_folder() / "assets" / filename;
    }

    // =========================================================================
    // The Pictures: load_player_sheet
    // =========================================================================
    // The sheet is a grid of 32x32 cells. The player's first three cells, in its top row, are
    // all we need. Each picture is held by its bottom centre (pixel {16, 32}): drawing it at
    // (x, ground_y) rests the character's feet on the ground.
    [[nodiscard]] neutrino::atlas load_player_sheet() {
        const neutrino::image sheet = neutrino::load_image(asset_path("arcade_platformer.png"));
        const neutrino::image_bank pictures =
            neutrino::slice_grid(sheet, {.cell = {32, 32}, .count = 3}, neutrino::anchor::bottom_centre);
        // build_atlas packs the pictures onto a page on the CPU; atlas::create uploads it.
        return neutrino::atlas::create(neutrino::build_atlas(pictures), neutrino::atlas_texture_format::rgba);
    }

    // The walk: pictures 0, 1, 2 and 1 again, 100 ms each, over and over.
    [[nodiscard]] neutrino::sprite make_walk(const neutrino::atlas& sheet) {
        neutrino::sprite_builder b;
        b.frame(sheet.address(0), 100ms)
         .frame(sheet.address(1), 100ms)
         .frame(sheet.address(2), 100ms)
         .frame(sheet.address(1), 100ms)
         .loop(neutrino::sprite_loop::loop);
        return std::move(b).build();
    }

    // =========================================================================
    // The Scene: main_scene
    // =========================================================================
    class main_scene final : public neutrino::base_scene {
    public:
        main_scene() = default;

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // The game plays its sprites: each instance moves on by the tick. A sprite never
            // advanced stays on its frame, and a paused scene gets no fixed_update, so its
            // sprites stand still.
            m_player.advance(dt);

            // Press Escape to pop the scene and cleanly exit.
            if (in.pressed(neutrino::key::escape)) {
                std::cout << "[Tutorial 02] Escape pressed - exiting\n";
                neutrino::pop_scene();
            }
        }

        void render() override {
            // 1. Draw sky background.
            neutrino::draw_rect_fill(
                neutrino::rect{0, 0, logical_width, logical_height},
                neutrino::color{90, 160, 230, 255}
            );

            // 2. Draw ground strip.
            constexpr int ground_y = 300;
            constexpr int ground_height = logical_height - ground_y;

            // Green grass layer
            neutrino::draw_rect_fill(
                neutrino::rect{0, ground_y, logical_width, 10},
                neutrino::color{80, 185, 95, 255}
            );
            // Brown soil layer
            neutrino::draw_rect_fill(
                neutrino::rect{0, ground_y + 10, logical_width, ground_height - 10},
                neutrino::color{110, 75, 45, 255}
            );

            // 3. Draw the player sprite standing on the ground!
            // Because its pictures are held by their bottom centre, passing y = ground_y puts the
            // character's feet directly on top of the grass. The scale works about that point.
            neutrino::draw_sprite(
                neutrino::render_pos{m_player_x, ground_y},
                m_player,
                {.scale = sprite_scale}
            );
        }

    private:
        // Members are made in the order they are declared, and go in the reverse order:
        // 1. m_sheet owns the uploaded pictures;
        // 2. m_idle and m_walk describe sprites over them (a still, and the walk);
        // 3. m_player plays one of them. It owns nothing: a copyable value.
        // The scene is made once the application is ready, so the atlas can be uploaded here.
        neutrino::atlas m_sheet = load_player_sheet();
        neutrino::sprite m_idle = neutrino::sprite::create(m_sheet.address(0));
        neutrino::sprite m_walk = make_walk(m_sheet);
        neutrino::sprite_instance m_player{m_idle};

        // Player position in logical render coordinates.
        float m_player_x{120.0f};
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
            cfg.title = "Neutrino Tutorial 02 - One Sprite on Screen";
            cfg.width = window_width;
            cfg.height = window_height;
            cfg.flags = neutrino::window_flags::resizable;

            // Fixed 640x360 virtual design resolution, letterboxed to the window.
            cfg.logical_size = neutrino::dim{logical_width, logical_height};
            cfg.scale = neutrino::scale_mode::letterbox;

            return cfg;
        }
    };

} // namespace

// SDL entry point macro linking the application to SDL's main loop.
NEUTRINO_MAIN(tutorial_app)
```

---

## Step-by-step walkthrough

### 1. Cutting the sheet (`slice_grid`)

```cpp
const neutrino::image sheet = neutrino::load_image(asset_path("arcade_platformer.png"));
const neutrino::image_bank pictures =
    neutrino::slice_grid(sheet, {.cell = {32, 32}, .count = 3}, neutrino::anchor::bottom_centre);
```

`load_image` decodes the PNG into an `image`: CPU pixels, no GPU involved. `slice_grid` cuts it into a grid of 32 × 32 cells, row by row, and `count = 3` keeps the first three: the player's walk in the top row. The result is an `image_bank`, a numbered list of pictures. `slice_grid` also takes a `margin` round the sheet and a `spacing` between cells, for sheets laid out as Tiled describes a tileset; `slice_image` cuts rectangles you list instead, as [Step 3](./step-03-moving-with-keyboard.md) does.

`asset_path` is the tutorial's own helper:

```cpp
// The build copies the tutorials' assets beside the program, into assets/
// (tutorials/CMakeLists.txt), so they are found wherever the program runs from.
[[nodiscard]] std::filesystem::path asset_path(const std::string& filename) {
    return neutrino::program_folder() / "assets" / filename;
}
```

The sheet ships beside the program. `tutorials/CMakeLists.txt` copies the tutorials' assets, the files of `tutorials/assets` it lists in `NEUTRINO_TUTORIALS_ASSETS`, into an `assets` folder next to the programs: `build/bin/assets`, or `build/bin/<config>/assets` with a multi-config generator such as Visual Studio's. It copies a changed file again, and every tutorial that loads them depends on the target that copies them, `neutrino_tutorials_assets`. `neutrino::program_folder()`, from `<neutrino/program_folder.hh>`, is the folder of the program's executable (in a macOS bundle, its resources), not the current folder, so the helper finds the sheet whatever folder the program is started from. A game ships its data the same way; see [the program's folder](../concepts/game-files.md#the-programs-folder).

### 2. The bottom-centre pivot

In 2D platformers, holding pictures by their top-left corner leads to tedious maths: every picture of a slightly different height makes the character's feet sink into the ground or float above it.

The last argument of `slice_grid` is the pivot every picture is held by: `anchor::bottom_centre`, pixel `{16, 32}` of a 32 × 32 cell. That point is **where the character's feet touch the floor**, so drawing at `y = ground_y` stands the character on the grass:

```cpp
neutrino::draw_sprite(
    neutrino::render_pos{m_player_x, ground_y},
    m_player,
    {.scale = sprite_scale}
);
```

The scale works about the pivot too, so the feet stay on the grass at any scale. Pictures of different sizes line up by their pivots, which keeps an animation from jittering.

### 3. Uploading: `build_atlas` and `atlas::create`

```cpp
// build_atlas packs the pictures onto a page on the CPU; atlas::create uploads it.
return neutrino::atlas::create(neutrino::build_atlas(pictures), neutrino::atlas_texture_format::rgba);
```

`build_atlas` packs the bank's pictures onto pages, still on the CPU. `atlas::create` uploads the pages as textures and returns an `atlas`, which owns them: it is move-only, and the textures go when it does. Picture `i` of the atlas is entry `i` of the bank, named by `m_sheet.address(i)`.

An atlas samples its pictures linearly when they are drawn at another size. Pixel art that should stay sharp when scaled passes `texture_filter::nearest` as the next argument; [Drawing part 3](./drawing/03-camera-and-parallax.md) does.

### 4. Describing sprites

```cpp
neutrino::sprite m_idle = neutrino::sprite::create(m_sheet.address(0));
neutrino::sprite m_walk = make_walk(m_sheet);
```

A `sprite` is frames, each a picture and how long it is shown. `sprite::create(address)` makes a **still**: one picture that lasts forever. The walk has four frames, picture 1 shown twice, so `make_walk` adds them one at a time with a `sprite_builder`:

```cpp
neutrino::sprite_builder b;
b.frame(sheet.address(0), 100ms)
 .frame(sheet.address(1), 100ms)
 .frame(sheet.address(2), 100ms)
 .frame(sheet.address(1), 100ms)
 .loop(neutrino::sprite_loop::loop);
return std::move(b).build();
```

`sprite_loop::loop` starts the walk again after its last frame; `sprite_loop::once` would stop on it. A sprite owns no texture: it holds the addresses of its pictures, which must stay valid, so the atlas has to outlive it.

### 5. Playing it: `sprite_instance`

```cpp
neutrino::sprite_instance m_player{m_idle};
```

A `sprite_instance` is a sprite playing: the sprite's id and a playhead. It is a small copyable value that owns nothing. Nothing advances it behind the scene's back; the scene does, once per fixed step:

```cpp
m_player.advance(dt);
```

This is deliberate. The animation follows the simulation clock: a paused scene gets no `fixed_update`, so its sprites stand still, and a game that wants slow motion passes a smaller `dt`. The player plays the idle still here, so advancing it changes nothing yet; in Step 3 it switches to the walk.

### 6. Members in order

```cpp
neutrino::atlas m_sheet = load_player_sheet();
neutrino::sprite m_idle = neutrino::sprite::create(m_sheet.address(0));
neutrino::sprite m_walk = make_walk(m_sheet);
neutrino::sprite_instance m_player{m_idle};
```

C++ makes members in the order they are declared and destroys them in the reverse. Declaring the atlas, then the sprites over it, then the instance that plays one means each is made from something that already exists, and goes before what it depends on.

The scene is made after the application is ready, so the atlas can be uploaded in a member initialiser. An application that owned an atlas itself would make it in `ready()` and release it in `teardown()`, while the renderer is still alive.

---

## Building and running

The tutorials are built by default (`NEUTRINO_NEUTRINO_BUILD_TUTORIALS` is `ON`). To build and run Step 2:

```bash
cmake --build build --target neutrino_tutorial_02_one_sprite
./build/bin/neutrino_tutorial_02_one_sprite
```

You will see the 640x360 canvas, letterboxed in a 1280x720 window, with the blue sky, the green grass, and the character standing on the ground at twice its size.

Press <kbd>Escape</kbd> to exit cleanly.

---

## Next step

Now that our character is in the world, in **[Step 3: Moving with the keyboard](./step-03-moving-with-keyboard.md)** we will wire up player controls:
- Inspecting the input snapshot in `fixed_update`
- Running left and right with <kbd>A</kbd> / <kbd>D</kbd> or arrow keys
- Flipping the sprite horizontally based on movement direction
- Switching between the idle, walk and jump sprites
