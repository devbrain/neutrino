---
sidebar_position: 5
title: Sprites
description: How Neutrino structures 2D sprite graphics — pictures packed into atlases, sprites made of pictures and durations, and the instances a game advances and draws.
---

# Sprites

In many 2D game frameworks, a "Sprite" is a monolithic class that bundles together an image file, a GPU texture,
an animation clock, an (x, y) world position, and rendering code.

In a non-trivial game, that coupling quickly causes friction:
- **Redundant GPU Memory:** Fifty goblins should share one texture, not upload fifty.
- **Coupling Appearance to Position:** A sprite is *what an object looks like*, not *where a physics body lives*. Storing world positions in sprite classes leads to synchronisation bugs between physics and rendering.
- **Hidden clocks:** An animation that advances on its own keeps playing while the game is paused, and cannot be slowed down, replayed or tested without a running frame loop.
- **Teardown bugs:** A texture released while something still draws from it, or released after the renderer is gone, crashes on exit.

Neutrino splits a sprite into pieces with one job each:

```mermaid
flowchart LR
    Bank["<b>1. image_bank</b><br/>Pictures on the CPU<br/><i>(pixels, id, pivot)</i>"]
    Atlas["<b>2. atlas</b><br/>Pictures packed and uploaded<br/><i>(named by atlas_address)</i>"]
    Sprite["<b>3. sprite</b><br/>Frames: a picture and a duration<br/><i>(and what happens after the last)</i>"]
    Inst["<b>4. sprite_instance</b><br/>A sprite playing<br/><i>(advanced by the game)</i>"]
    Draw["<b>5. draw_sprite()</b><br/>Its current frame<br/><i>(at the game's position)</i>"]

    Bank -->|"build_atlas()<br/>atlas::create()"| Atlas
    Atlas -->|"sprite::create()<br/>sprite_builder"| Sprite
    Sprite -->|"sprite_instance{sprite}"| Inst
    Inst -->|"advance(dt) in fixed_update"| Inst
    Inst --> Draw
```

The sprite system stores no position: the game passes one to every draw. It keeps no clock either:
the game advances each instance in `fixed_update`, so a paused scene's sprites stand still.

---

## Vocabulary at a glance

| Type | Header | Role | Ownership |
|---|---|---|---|
| `image`, `image_bank` | `<neutrino/video/image.hh>` | CPU pixels; a bank is numbered pictures, each with the game's id and a pivot | Plain values |
| `slice_grid`, `slice_image` | `<neutrino/video/image/image_slicer.hh>` | Cut a sheet image into a bank | Free functions |
| `anchor` | `<neutrino/video/anchor.hh>` | A point of a picture: where it is held when drawn | Value |
| `image_atlas`, `build_atlas` | `<neutrino/video/atlas/image_atlas.hh>` | A bank packed onto pages, on the CPU | Move-only |
| `atlas`, `load_picture` | `<neutrino/video/atlas/atlas.hh>`, `picture_loader.hh` | The pages uploaded to the GPU | Move-only owner; released when it goes |
| `atlas_address` | `<neutrino/video/atlas/image_atlas.hh>` | Picture `i` of an atlas | Value; good while the atlas is |
| `sprite`, `sprite_builder`, `sprite_id` | `<neutrino/video/sprite/sprite.hh>` | Frames (picture and duration) and a loop mode | `sprite` is a move-only owner; `sprite_id` names it |
| `sprite_instance`, `sprite_event` | `<neutrino/video/sprite/sprite_instance.hh>` | A sprite playing | Copyable value that owns nothing |
| `draw_sprite` | `<neutrino/video/sprite/draw_sprite.hh>` | Draws a frame, or an instance's current frame | Free function |

`<neutrino/video/sprite.hh>` includes the atlas and sprite headers together.

---

## 1. Pictures and atlases

A **picture** is one entry of an uploaded atlas, named by its `atlas_address`. Pictures start as
CPU images in an `image_bank`; `build_atlas` packs the bank onto pages on the CPU, and
`atlas::create` uploads the pages. Picture `i` of the atlas is entry `i` of the bank.

Most games cut their pictures from a sheet. This is the platformer tutorial's, from
`tutorials/02_one_sprite/main.cc`:

```cpp
[[nodiscard]] neutrino::atlas load_player_sheet() {
    const neutrino::image sheet = neutrino::load_image(asset_path("arcade_platformer.png"));
    const neutrino::image_bank pictures =
        neutrino::slice_grid(sheet, {.cell = {32, 32}, .count = 3}, neutrino::anchor::bottom_centre);
    // build_atlas packs the pictures onto a page on the CPU; atlas::create uploads it.
    return neutrino::atlas::create(neutrino::build_atlas(pictures), neutrino::atlas_texture_format::rgba);
}
```

- **`slice_grid`** cuts a grid of equal cells, row by row; `grid_params` also takes a `margin`
  round the sheet and a `spacing` between cells, as Tiled describes a tileset, and `count`
  stops after that many cells. **`slice_image`** cuts the rectangles you list, in their order.
- **The pivot** is the point a picture is held by when drawn, and what it scales and turns
  about. It is an `anchor`: a fraction of the picture (`anchor::bottom_centre`,
  `anchor::fraction(0.5f, 0.25f)`) or a pixel of it (`anchor::pixel(12, 31)`, say a
  character's feet). Pictures of different sizes line up by it. Unset, it is the top-left.
- **A parser** of a multi-picture file fills a bank with `image_bank_builder`, giving each
  picture its id and pivot in `add(picture, id, pivot)`. The id is the game's key (a tile
  number, a character code); `image_atlas::find_by_id(id)` finds the picture before upload.
- **One image** becomes an atlas of one picture with `load_picture(path)` or
  `load_picture(bytes)` (`<neutrino/video/atlas/picture_loader.hh>`): its picture is
  `address(0)`, held by its top-left.

`atlas::create(pictures, format, filter, producer)`:

- **`filter`** is how a picture is sampled when drawn at another size: `texture_filter::linear`
  by default; pass `texture_filter::nearest` for pixel art.
- **`producer`** makes the atlas again after a render device reset: typically the code that
  built it, `[] { return neutrino::build_atlas(load_bank()); }`. Without one the atlas is lost
  then, which ends the application, unless it runs with `texture_loss_policy::cpu_images`.
- It needs a ready application. A scene is made once the application is ready, so a scene can
  upload its atlases in member initialisers.

An `atlas` is an **owner**, as a `font` or a `texture` is: move-only, released when it goes.
`address(i)` names its pictures, and an address is good while the atlas is. Drawing a picture of
an atlas that went throws. An atlas about to go names nothing: `load_picture(file).address(0)` does
not compile, as the atlas would be gone at the end of the line. There is no empty atlas; code that
gets its atlas later holds a `std::optional <atlas>`.

A picture can be drawn on its own with `draw_picture()`; see
[Atlas pictures](./drawing/pictures-and-textures.md#atlas-pictures).

---

## 2. Sprites

A **`sprite`** is frames, each a picture and how long it is shown, and what happens after the last
one: `sprite_loop::loop` starts again, `sprite_loop::once` stays on the last frame.

```cpp
using namespace std::chrono_literals;

neutrino::sprite coin = neutrino::sprite::create(sheet.address(4), 6, 80ms, neutrino::sprite_loop::loop);
neutrino::sprite flag = neutrino::sprite::create(sheet.address(9));   // a still
```

- `create(first, count, each, loop)` plays `count` consecutive pictures of one atlas, each for
  `each`: above, pictures 4 to 9.
- `create(image)` is a **still**: one frame that lasts forever.
- `create(frames, loop)` takes a span of `sprite_frame{image, duration}`.

When the frames are not consecutive, `sprite_builder` adds them a frame or a run at a time. From
the platformer tutorial:

```cpp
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
```

A sprite loops unless `loop()` says otherwise. The frames are checked as they are added, the
whole by `build()`; a duration that is not finite and positive, or a picture that is not of an
uploaded atlas, throws.

What a sprite is and is not:

- **It holds addresses, not pictures.** A sprite owns no GPU resource; its pictures are looked
  up at each draw, and they may come from any atlas, on any page. The atlas must outlive it.
- **It is an owner** all the same, as a `font` is: move-only, unregistered when it goes.
- **It is named by a `sprite_id`.** Drawing and the queries take the id; a sprite is passed as
  it is and converts. A sprite about to go converts to nothing:
  `sprite_id id = sprite::create(…)` does not compile.
- **There is no empty sprite.** Code that gets its sprite later holds a `std::optional <sprite>`.

---

## 3. Sprite instances

A **`sprite_instance`** is a sprite playing: the sprite's id and a playhead. It is a copyable
value that owns nothing, and the game advances it in its scene's `fixed_update`:

```cpp
void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
    // The game plays its sprites: each instance moves on by the tick. A sprite never
    // advanced stays on its frame, and a paused scene gets no fixed_update, so its
    // sprites stand still.
    m_player.advance(dt);
    // ...
}
```

- **`advance(dt)`** returns what happened, as `sprite_event` flags: `frame_changed`, `looped`,
  `finished`. Test one with `has(...)`; `frame_changed()`, `looped()` and `finished()` give the
  same answers until the next advance.

  ```cpp
  if (neutrino::has(m_hero.advance(dt), neutrino::sprite_event::finished)) { /* the jump landed */ }
  ```

- **Time carries over.** The leftover of one advance goes into the next, and one advance can
  pass several frames. A looping sprite never finishes; one played once reports `finished` on
  the advance that reaches its end and stays on its last frame.
- **No advance, no motion.** A paused scene gets no `fixed_update`, so its instances stand
  still. Playing faster or slower is scaling the `dt` passed in.
- **Copies play on their own.** Two enemies share a starting phase by copying one instance.
- **Switching is assignment.** `hero = sprite_instance{walk}` starts another sprite from its
  beginning, `hero = sprite_instance{walk, hero.elapsed()}` keeps the time, and
  `hero = sprite_instance{hero.sprite()}` restarts.

Since a new instance starts its sprite from the first frame, the platformer assigns one only when
the sprite changes (`tutorials/03_keyboard_movement/main.cc`):

```cpp
if (m_on_ground) {
    const neutrino::sprite_id wanted = move_left != move_right ? m_walk : m_idle;
    if (m_player.sprite() != wanted) {
        m_player = neutrino::sprite_instance{wanted};
    }
}
```

The sprite must outlive its instances: advancing or drawing an instance of a sprite that went
throws. There is no empty instance; code that gets its instance later holds a
`std::optional <sprite_instance>`.

### Declare them in order

Members are made in the order they are declared and destroyed in the reverse, so a scene declares
the atlas, then the sprites over it, then the instances playing them:

```cpp
neutrino::atlas m_sheet = load_player_sheet();
neutrino::sprite m_idle = neutrino::sprite::create(m_sheet.address(0));
neutrino::sprite m_walk = make_walk(m_sheet);
neutrino::sprite_instance m_player{m_idle};
```

An application that owns atlases or sprites itself releases them in `teardown()`, while the
renderer is still alive, not in its destructor.

---

## 4. Drawing sprites

```cpp
#include <neutrino/video/sprite/draw_sprite.hh>

neutrino::draw_sprite(position, m_player, params);        // an instance's current frame
neutrino::draw_sprite(position, m_coin, 2, params);       // frame 2 of a sprite
```

`draw_sprite` draws the frame's picture as [`draw_picture()`](./drawing/pictures-and-textures.md#drawing-a-picture)
draws it, with the same `quad_params`: held by the picture's own pivot unless `params.pivot` is
set, and scaled, flipped, turned, tinted and cropped about it.

The position's type decides the space:

| Position | Space |
|---|---|
| `point` | Render space, whole pixels |
| `render_pos` | Render space, with fractions; the `pixel_snap` policy may round them |
| `world_pos` | World space, through the scene's [camera](./drawing/camera.md); the scale is multiplied by its zoom |

The platformer flips its character to face where it runs. The pivot is the bottom centre, so the
character turns on the spot:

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

There is no sprite batch. Sprites are drawn in call order, on the layer pushed at the time, so
what is in front is a matter of declared layers, call order and the game's own sort; see
[drawing order](./drawing/painter.md#drawing-order).

A sprite can also be the mouse pointer, animated by the window system; see
[the mouse pointer](./window-and-pointer.md#the-mouse-pointer).

---

## 5. Queries

| Call | Gives |
|---|---|
| `get_picture_properties(address)` | The picture's `rect` (`{0, 0, w, h}`) and its `pivot`, in its own pixels |
| `get_sprite_properties(id)` | `frame_count`, `loop` and `duration`: the frames' durations added up; infinite for a still |
| `get_sprite_frame_properties(id, frame)` | The frame's `image` and `duration`, and its picture's `rect` and `pivot` |
| `sprite_frame_at(id, elapsed)` | The frame shown `elapsed` after the start |

`sprite_frame_at` is pure: it needs no instance, which suits animated tiles that run on one clock
of the game's own. A frame is shown from its start up to, not including, its end; past the
duration a looping sprite starts again and one played once stays on its last frame. Each query
throws for an unknown sprite, a frame out of range, or a picture whose atlas went.

---

## 6. Common Pitfalls

- **Forgetting to advance:** An instance that is never advanced shows its first frame for good.
  Advance it in `fixed_update`, not in `render()`, so it follows the simulation clock.
- **Restarting every tick:** Assigning `sprite_instance{walk}` every step keeps the walk on its
  first frame. Assign only when the sprite changes.
- **Members in the wrong order:** An instance declared before its sprite, or a sprite before its
  atlas, is made from something not yet made. Declare atlas, sprites, instances.
- **Making them too early:** `atlas::create`, `sprite::create` and `sprite_instance` need a
  ready application. A scene's members are fine; an application's members built in its
  constructor are not. Make those in `ready()`.
- **Drawing at a `world_pos` without a camera:** It throws. Call `set_camera()` first.

The tile-map renderer (`<neutrino/video/world.hh>`) still has sprite sheets of its own for its
tiles. That code is due to be redesigned; a game draws its actors with the sprites on this page.

---

## Next

- [Drawing](./drawing/index.md) — pictures, primitives, the camera, layers and the painter state.
- [The frame](./the-frame.md) — the fixed steps that advance every instance.
