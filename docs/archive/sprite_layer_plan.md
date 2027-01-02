# Sprites — the RM2 plan

Status: **designed with the user 2026-12-17; done 2026-12-19 with step 6.** The world
renderer's port (S17) and the old layer it draws with moved to RM11. Decision record:
[`render_model.md`](../render_model.md) R62. Public contract and steps:
[`painter.md`](../painter.md) §2.20 and RM2. Trello: **[P3.7]**.

This plan replaces the one written on 2026-11-03/04, whose decisions D1–D18 predated the
painter. The user reopened them on 2026-12-17, and the old plan is in git.

---

## 1. The model

The user's vision:

1. **Sprites live in atlases.** The game builds an atlas on the CPU, from images or a bank.
2. **It uploads the atlas to the GPU,** which gives an `atlas` object.
3. **It creates sprite objects that describe sprites:** which images, for how long each,
   looping or not.
4. **It instantiates a sprite object** wherever something plays it: a hero, each coin, each
   explosion.
5. **It draws with the standard pattern:** `draw_sprite(position, instance)`.

```cpp
// 1-2. Build the atlas on the CPU (pivots given here), then upload it
atlas sheet = atlas::create(build_atlas(bank));          // owner; converts to atlas_id
atlas m_img = load_picture(assets::rotozoom_bmp);        // or one picture from a file

// 3. Sprite objects: owners, as fonts are
sprite walk = sprite::create(a_run_of_frames, sprite_loop::loop);
sprite coin = sprite::create(sheet.address(4), 6, 80ms, sprite_loop::loop);
sprite flag = sprite::create(sheet.address(9));         // a still
sprite_builder b;
b.frame(sheet.address(12), 120ms).frame(sheet.address(13), 200ms).loop(sprite_loop::once);
sprite jump = std::move(b).build();                      // as image_bank_builder builds

// 4. Instances: copyable values, advanced by the game
sprite_instance hero{walk};
const sprite_event e = hero.advance(dt);                 // in fixed_update
if (has(e, sprite_event::finished)) { … }
hero = sprite_instance{jump};                            // switching is assignment

// 5. Drawing: the position first, as draw_picture and draw_text take it
draw_sprite(pos, hero);                                  // its current frame
draw_sprite(pos, paddle, 7);                             // a sprite at a frame index
draw_sprite(world_pos{x, y}, hero);                      // through the camera (§2.12)
```

## 2. Decisions

All of these were decided with the user on 2026-12-17.

### Atlases and pictures

- **S1. An atlas is an owner, as a font is.**
  - `atlas::create(image_atlas&&, atlas_texture_format, texture_filter, atlas_producer)`
    takes what `register_atlas` takes today.
  - It is move-only and released when it goes. It converts to `atlas_id` from an lvalue
    only; the rvalue conversion is deleted, as `font`'s is. `address(i)` names a picture,
    and is refused on a temporary for the same reason: `load_picture(f).address(0)` would
    name a picture of an atlas already released.
  - An address into a released atlas fails loudly at the draw (ENFORCE, which ends the
    application, R57), as a `font_id` whose font is gone does.
  - `register_atlas` and `unregister_atlas` leave the public API: loaders and the engine
    call them internally.
  - A device reset restores the atlas as today: from its producer, or from the copy kept
    under `texture_loss_policy::cpu_images`.
  - *Why:* API consistency. `texture` and `font` (P12) are owners made by a static
    `create`, and drawing tutorials 14 and 15 wrote their own owners around
    `register_atlas` / `unregister_atlas`, as games did for fonts before P12.
- **S2. `load_picture(path | bytes, format, filter)` returns an `atlas`,** holding one
  picture, `address(0)`. *Why:* the user found `atlas m_img = load_picture(file);`
  natural. Before, it returned the bare address of an atlas that nobody owned and that
  lived until exit.
- **S3. Every image carries a pivot.**
  - It is given when the CPU atlas is built, next to the image:
    `image_bank_builder::add(image, id, pivot)`. The pivot is the painter's `anchor` (a
    fraction of the image or a pixel in it) and defaults to the top-left.
  - The atlas carries it, and `draw_picture` uses it when `quad_params::pivot` is unset,
    as R51 promised ("the picture's own pivot").
  - A draw call's `quad_params::pivot` overrides it for that call. There is no per-frame
    pivot in a sprite.
  - *Why:* frames of different sizes need a common anchor. KE's sprite offsets are that,
    and KE centres them by hand today.
- **S4. `get_picture_properties(atlas_address)` returns `picture_properties`:** `rect`, the
  image's own rectangle `{0, 0, w, h}`, and `pivot`, in the image's pixels (`fpoint`; a
  fractional anchor can fall between pixels). `picture_size` goes. *Why:* one call, shaped
  like the sprite and font queries.
- **S5. No file format in RM2.**
  - Games build atlases in code, with `image_bank_builder` and pivots.
  - `slice_image(sheet, rects, pivot)` and `slice_grid(sheet, grid_params, pivot)` cut a
    sheet image into an `image_bank`, what `build_atlas` takes (decided with the user while
    building step 1). Picture *i* has id *i* and the pivot given, top-left by default; a game
    whose pictures need different pivots sets `bank.entries[i].pivot`. `grid_params` is
    Tiled's tileset grid: `cell`, a `margin` before the first row and column (none needed at
    the far edges, as Tiled counts), `spacing` between cells, and a `count` (unset: every
    whole cell), row by row. Each picture keeps the sheet's format, palette and colour key.
  - A data format comes when a game asks.

### Sprite objects

- **S6. A sprite object is an owner, as a font is.**
  - `sprite::create(…)` makes one, and so does `sprite_builder`'s `build() &&`.
  - It is move-only and unregistered when it goes. It converts to `sprite_id` from an
    lvalue only.
  - *Why:* the user wanted the API consistent with `texture::create` and `font::create`,
    and instances need a reference that can be checked, which an id is.
- **S7. A sprite object is images plus timing.**
  - It holds frames, each a `sprite_frame {atlas_address image; sim_duration duration;}`,
    and a `sprite_loop`: `loop` or `once`. Ping-pong comes when a game asks.
  - The images may lie in any atlas and on any page: an image is a rectangle on a GPU
    texture, named by its address.
  - It holds addresses, looked up at each draw, so it owns no GPU resource. A sprite whose
    atlas is gone fails loudly at the draw.
  - Durations are `std::chrono` durations: `create` and the builder take any (`80ms`, or
    `4s / 70.0f` for four ticks at 70 Hz), and the sprite stores `sim_duration`, the type
    of `dt` (in `<neutrino/durations.hh>` since 2026-12-18, so the sprite header needs no
    scene header).
- **S8. Two ways to make one, as the user chose.**
  - `create` overloads: a span of `sprite_frame`s and a loop mode; a run of consecutive
    images with one duration each, `create(first, count, each, loop)`; a still,
    `create(address)`.
  - `sprite_builder`: `frame(image, duration)`, `frames(first, count, each)`,
    `loop(sprite_loop)`, and `build() &&`, which returns the sprite itself. A built sprite
    loops unless `loop()` says otherwise.
  - A still is one frame that lasts forever (decided 2026-12-18): `loop`, with an infinite
    duration. An instance of it never changes frame, never loops and never finishes.
  - Each frame's duration is finite and positive, and each image a picture of an uploaded
    atlas, when the sprite is made: by `create`, and by the builder when a frame is added.
    Each frame also ends after the one before it, at a finite time (checked when the sprite is
    made, by the builder at `build()`): a duration lost in the sum of the ones before it would
    count for nothing, and a sum past what a float holds would read as a still's infinite
    duration.
- **S9. Queries are free functions on `sprite_id`,** as the font queries are on `font_id`:
  - `get_sprite_properties(id)` returns `sprite_properties`: the frame count, the loop mode
    and the total duration;
  - `get_sprite_frame_properties(id, i)` returns `sprite_frame_properties`: the frame's
    image and duration, and its image's `rect` and `pivot` (S4);
  - `sprite_frame_at(id, elapsed)` returns the frame index at a time. It is pure: animated
    tiles use it with a clock instead of an instance. A frame shows from its start up to,
    not including, its end. A time that is negative or not finite is refused (decided
    2026-12-18), as an instance's start will be.

### Instances

- **S10. `sprite_instance` is a copyable value:** a `sprite_id` and a playhead. It owns
  nothing, so two enemies can share a starting phase by copying one instance.
  `sprite_instance(sprite_id, sim_duration start = {})`, the start finite and not negative.
  A start past the sprite's length wraps for `loop`; for `once` it is the end, its last
  frame, and the first advance reports `finished` (decided 2026-12-18). There is no default
  constructor (decided 2026-12-18): an instance always plays a sprite, and code that has its
  instance later holds a `std::optional`.
- **S11. The game advances it:** `advance(dt)`, in the scene's `fixed_update`.
  - The leftover time carries over, and one advance may pass several frames.
  - A looping sprite never finishes; a still never changes frame, loops or finishes.
  - A `dt` that is negative or not finite is refused. A `dt` of 0 moves no time; the first
    advance of a `once` instance started at its end reports `finished` whatever its `dt`.
  - *Why:* the instance stays a plain value, with no per-scene pool and no handles that can
    dangle. A paused scene gets no `fixed_update`, so its instances stand still for free.
    The cost is that a game must make the call; a forgotten call shows as a frozen sprite.
- **S12. `advance` returns `sprite_event`, a flags enum** on neutrino's enum helper (as
  `scene_flags`): `none`, `frame_changed`, `looped`, `finished`. Several can happen in one
  advance. `finished()`, `looped()` and `frame_changed()` answer the same for the last
  advance. A `once` sprite reports `finished` on the advance that reaches its end, and
  nothing after. There are no callbacks: the game is already there to check.
- **S13. Switching is assignment:** `hero = sprite_instance{walk}` starts the other sprite,
  `hero = sprite_instance{walk, hero.elapsed()}` keeps the time, and
  `hero = sprite_instance{hero.sprite()}` restarts. There is no `play`, no `restart` and no
  speed: a game scales the `dt` it passes.
- **S14. The rest of the instance:** `frame()` (the current frame's index), `elapsed()`
  and `sprite()` (its sprite's id). `elapsed()` is the time in the current cycle: below the
  duration for `loop`, up to it for `once`, so it never grows past a cycle and keeps its
  precision in a long run (decided 2026-12-18). A still's counts from its start.

### Drawing and ordering

- **S15. `draw_sprite` takes the position first,** as `draw_picture` and `draw_text` do:
  `draw_sprite(position, const sprite_instance&, const quad_params& = {})` draws its current
  frame, and `draw_sprite(position, sprite_id, std::size_t frame, const quad_params& = {})`
  draws a sprite at a frame index, with no instance. The position is a `point`, a
  `render_pos` or a `world_pos` (S18). The frame's image is drawn as `draw_picture` draws
  it: scale, flip, rotation, tint, crop, and a pivot override.
- **S16. There is no `sprite_batch`.** Order comes from what the scene already has:
  - declared layers for categories that are also planes: the world, the HUD, anything
    styled on its own;
  - call order for the other categories;
  - the game's own `std::sort` for depth within a layer (y-sorting).

  *Why:* drawing is immediate, so categories are code order, and sorting is a few lines in
  a game that knows its own types. The batch was a third ordering system. Map objects sort
  with actors the same way: the game puts both in one list (the maps milestone gives the
  world renderer single objects to draw).

### Tiles and the camera

- **S17. No tileset render type.** `tileset_bundle` (which took `render_bundle` in on
  2026-12-19) and `bundle_handle` go. A tileset's tiles become an atlas, one picture per tile (`gid - first_gid` is the
  picture index), and each animated tile becomes a sprite. The world renderer draws them
  with `draw_picture` and `draw_sprite`. An animated tile's frame is
  `sprite_frame_at(sprite, elapsed)`, with the elapsed time passed in by the game. Only the
  types change: the frames drawn are the same. `world_tileset` stays: it is the map's data
  from Tiled (`first_gid`, collision objects, animations as tile ids), and its shape is the
  maps milestone's. *Moved to RM11 by the user 2026-12-19,* with everything about the world:
  the world will be refactored, and until then its code only has to compile.
- **S18. The camera is painter state, in its smallest cut** (painter.md §2.20):
  `video/painter/camera.hh`, `set_camera`, `with_parallax`, `world_pos` forms of
  `draw_sprite` and `draw_picture`, and `visible_world_bounds` (a `world_bounds`, named in
  step 5). It closes O4.

### Migration

- **S19. No backward compatibility.** Each step ports its users and deletes, in the same
  commit, what it leaves without users. There are no shims, aliases or forwarding headers,
  and every commit builds and passes its tests. Obsolete docs are deleted, not marked
  superseded.

## 3. What goes, and when

| Step (painter.md RM2) | Deleted |
|---|---|
| 1. atlas owner | public `register_atlas` / `unregister_atlas`, `picture_size` |
| 3. instances | the old `sprite_instance`, `sprite_set_handle::spawn` |
| 4. KE and Luxor | `sprite_cache`, `sprite_set_handle`, and whatever else only they used |
| 5. camera | `video/world/camera.hh` (the camera moved to the painter, the map math internal), `sprite_batch`, `draw_layer`, `sprite_draw`; `world_compositor`, `render_layer`, `layer_view` and `texture_layer` (their `draw` takes a `sprite_batch&`, and nothing outside the engine uses them), `world_rect`, `world_renderer::parallax_rest()` and its `draw` with an after-layer callback, with `test_sprite_batch.cc`, `test_world_compositor.cc`, `test_world_draw.cc`'s cases for them and `world_sprite_integration.md` §9; the website's row waits for its rewrite |
| 6. what the world does not use | `sprite_def`, `sprite_def_builder`, `sprite_set`, `atlas_loader` (Aseprite), and their tests; Luxor's `.spr` parser gets a `sprite_grid` of its own; `images_atlases_sprites.md`'s sections on them |
| RM11, the world renderer | `tileset_bundle`, `bundle_handle`, then the rest of the old layer: `sprite_sheet`, `sprite_visual`, `sprite_appearance`, `sprite_animation`, `sprite_state`, `sprites_manager` with its `service_locator` slot and the tick in `application::on_update`, `resource_registry`, `image_identity`, the old `draw_sprite` and `sprite_draw_params`, and their tests; what is left of `images_atlases_sprites.md` §3.5–3.8 and §4–§5 |

`video/sprite/` holds only the new layer since 2026-12-19, ahead of RM11: at the user's word
the old layer moved into `video/world/`, its draw calls, builders and manager internal, and
`render_bundle` merged into `tileset_bundle`, its one user. The same day the user had the
old layer's functions that only tests used deleted: the sheet's names (`find_visual_ref`,
named visuals, `bind`, `find`), the sheet built from a CPU atlas and
`register_sprite_sheet(image_atlas&&)`, and the fixed-appearance states with
`set_sprite_state_appearance`, `restart_sprite_animation`, `switch_sprite_animation` and
`sprite_state_finished`; a state now always plays an animation.

## 4. Risks

| Risk | Plan |
|---|---|
| KE's frames must stay identical (the exit), but its old animations were ticked by the engine with each frame's own `dt`, so they never ran the same way twice | Compare frames with no animation in progress, or keep KE's own tick counters where an animation must match frame for frame (step 4) |
| A game forgets `advance` | Its sprite is frozen on screen: visible at once, and documented in the tutorial |
| `sprite_frame_at` for animated tiles needs a clock the world renderer never had | The game passes its elapsed time to the renderer's `draw` (step 6); a clock of the scene's is not needed |
