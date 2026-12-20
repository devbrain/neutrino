---
sidebar_position: 0
title: Concepts
description: The model behind the engine — how it thinks about time, space, resources and collision.
---

# Concepts

These pages explain the engine's model: not what each function is called, but why the pieces are
shaped the way they are. They are meant to be read in roughly this order the first time, and dipped
into afterwards.

For exhaustive signatures, see the [API reference](pathname:///api/). For a single worked
example that touches most of this, see the [tutorial](../tutorial/index.md).

## Available now

Read these in order — together they describe the shape of every frame your game runs and how space and time are structured.

- **[The frame](./the-frame.md)** — one simulation clock, fixed steps, rendering as an event, and
  why `fixed_update` receives a constant `dt`.
- **[Scenes](./scenes.md)** — the stack, lifecycle hooks, full screens versus overlays, why
  changes are queued rather than immediate, and transitions between scenes.
- **[Input](./input.md)** — the per-frame snapshot, why edges and held state are different things,
  and the two spaces a pointer position can be in.
- **[Window and renderer coordinates](./window-and-renderer-coordinates.md)** — window points,
  drawable pixels, logical canvases, and practical input mapping with HiDPI and bars.
- **[The window and the mouse pointer](./window-and-pointer.md)** — fullscreen, window size, title
  and icon while the game runs, and the pointer: hidden, the system's arrow, a picture or an
  animation.
- **[Coordinate spaces](./coordinate-spaces.md)** — window, render, and world space; the strong quantity
  types (`world_pos`, `world_delta`, `world_velocity`) that prevent space confusion at compile time.
- **[Sprites](./sprites.md)** — pictures packed into atlases (`atlas`), sprites made of their
  pictures and durations (`sprite`), and the instances a game advances and draws
  (`sprite_instance`).
- **[Drawing](./drawing/index.md)** — eleven pages: the painter and its state, shapes and lines,
  pictures and textures, text, colour and blending, the camera, meshes and effects, a scene's
  layers and compositor, and how scenes' pictures are stacked and changed by transitions.
  The [guides](../guides/planning-a-games-picture.md) plan whole games' pictures with them, and
  the [how-to pages](../howto/index.md) solve common tasks.
- **[The player's files](./player-files.md)** — settings and saves in the place each platform
  keeps for them, named by `application_config`'s organization and application name.

## Planned

The remaining pages are being written. Until each lands, the header comments in the corresponding
public header are the best source — they are extensive, and several of these pages will be drawn
directly from them.

| Page | Covers | Header |
|---|---|---|
| Tile worlds | Tiled loading, tilesets, map layers (the tile-map renderer is due to be redesigned) | `world/` |
| Physics | Body kinds, the four passes, move-and-slide, targets vs velocities, owner slots, events | `physics/collide/world.hh` |
| Audio | Effects, music, the PC speaker, codec registration | `audio/audio.hh` |
| Resource lifetime | Owners (atlas, font, texture, sprite), device resets, `ready()` and `teardown()` | `application.hh` |
