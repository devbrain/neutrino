# The video module's layout

Where the files of `include/neutrino/video/` and `src/neutrino/video/` live, and the rules that
keep them there (2026-12-04).

## Directories, lowest first

| Directory | What it holds | Public headers |
|---|---|---|
| *(root)* | Value types every layer shares; the device; the WITH_ blocks that bind a target or lock pixels | `color.hh`, `blend_mode.hh`, `flip_mode.hh`, `alpha_mode.hh`, `line_style.hh`, `anchor.hh`, `device.hh` (renderer, render size, pixel snap, coordinate mapping, `draw_failure_count`, `trim_texture_pool`), `with_blocks.hh` (`WITH_TARGET`, `WITH_PIXELS`) |
| `image/` | CPU pixels | `image`, `image_builder`, `image_bank`, `image_bank_builder`, `image_loader`, `image_slicer`, `palette`, `bitmask` |
| `texture/` | GPU pixels | `texture`, `texture_pool_stats`, `screenshot` |
| `atlas/` | Pictures packed into pages, their addresses, their upload | `atlas_id`, `image_atlas`, `atlas` (`atlas::create`, `get_picture_properties`), `picture_loader` (`load_picture`: one image to an `atlas`) |
| `painter/` | The painter: its state and camera, the draw calls, a scene's layers and compositor | `painter_state`, `camera`, `primitives`, `draw_texture`, `draw_picture`, `layer_id`, `layer_ops`, `layer_settings`, `layer_style`, `composition` |
| `text/` | Fonts, glyph atlases, text layout | `font`, `glyph_atlas`, `glyph_mapping`, `text_layout` |
| `sprite/` | Sprites, their instances, and `draw_sprite` | `sprite`, `sprite_instance`, `draw_sprite` |
| `world/` | Tile-world rendering, and the old sprite layer it draws with until RM11 replaces both | `world_renderer`, `tileset_bundle`, `resource_cache`; `sprite_sheet`, `sprite_appearance`, `sprite_animation`, `sprite_state` (the old layer; its draw calls, builders and manager are internal) |
| `canvas/` | CPU pixels the program draws on, shown through the painter | `canvas` (`indexed_canvas`, `rgba_canvas`, `canvas_lock`), `pixel_color` |

`geometry_types.hh` (`point`, `rect`, `dim`, `insets`, the world types) sits beside
`coordinates.hh` in `include/neutrino/`: physics and the world model use it as much as video.

## Rules

- **Dependencies point down.** A directory includes its own files and the directories above it
  in the table; `text/` and `sprite/` sit side by side and include neither each other, and so
  do `world/` and `canvas/`.
  `test/check_video_layers.cmake` checks it (ctest `video_layers`). One exception is listed
  there: the internal `unregister_atlas()` asks the old layer's sprite manager, in `world/`,
  whether a sheet still uses the atlas, until the old sprite layer goes (RM11).
- **`src` mirrors `include`.** A public header's definitions are at the same relative path
  under `src/neutrino/`; internal headers sit beside the code they serve. The SDL mappings of
  the value types are in `src/neutrino/video/sdl/`. What binds a texture as the render target
  (`texture::bind`, `to_image`, `renderer_target_scope`) is the painter's, so it is defined in
  `src/neutrino/video/painter/texture_target.cc`.
- **One umbrella per directory**, `video/<dir>.hh` beside it: `image.hh`, `texture.hh`,
  `atlas.hh`, `painter.hh`, `text.hh`, `sprite.hh`, `world.hh`, `canvas.hh`. `neutrino.hh`
  includes them.
  Engine code includes the precise header, not the umbrella.
- **The draw calls share one internal header**, `src/neutrino/video/painter/draw_common.hh`:
  `DRAW_CHECK`, the painter state a call reads, pixel snapping, tint, and the flipped geometry
  of a picture drawn through textured triangles. The old sprite layer's draw calls
  (`world/draw_sheet_sprite.cc`) use it too; the new `draw_sprite` draws through
  `draw_picture`.
