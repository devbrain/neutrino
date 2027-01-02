# Website review, 2027-01-02

What the website (website/docs, 54 pages) gets wrong against today's engine. The site was last
updated on 2026-12-20 (eaa166c3); 43 engine and tutorial commits have landed since. Every page
was read against include/neutrino, src/neutrino and the tutorial programs it quotes; about 390
code snippets were compared. Nothing was changed.

The site itself builds, and its strict link checks pass: no broken internal link, anchor or
image.

Severity: **high** = a snippet that does not compile, or a claim that sends a reader wrong;
**med** = out of date or missing something the page's topic should cover; **low** = minor.

## Status, 2027-01-02: fixed

Every finding below is fixed, except those about the tile-world framework (`world/`,
`video/world/`), which is going to be redesigned: it stays a topic without a page.
- **Pages.** The pages named below were corrected, and new ones cover what §5 lists: the canvas
  and palettes, Simplex (a concept page and the simplex tutorial track), audio, physics, the UI,
  and the game's own files (`fs/`, `program_folder()`).
- **How-to programs.** The How-to recipes are real programs now. They live in tutorials/howto,
  one card each of the `neutrino_howto` launcher, and every code block on those pages is an
  excerpt of them. Their pictures are taken by the tests in test/tutorials/howto; §6's first
  two points are void.
- **Engine defects.** Fixing the pages brought these to light, all fixed with tests:
  - a sensor reported `IGNORE` colliders;
  - an audio callback that created or destroyed sound owners, or replaced a callback, broke
    the callback dispatch;
  - in musac (9f5f1c3): a fade-out that ended a stop or a pause called the finish callbacks;
    `play()` left a paused stream paused, so a paused PC speaker stayed silent for good; and
    `play()` on a track that had played to its end sounded nothing and finished at once;
  - the PC speaker's `stop()` kept the queue its header says it drops, `play_mml` started the
    speaker without the effects volume, and a change of that volume reached a speaker only at
    its next `play()`.
- **Header comments.** They were corrected where the pages found them wrong: rectangles given
  by two corners, the Simplex palette, the UI's input.
- **API reference.** `NEUTRINO_NEUTRINO_BUILD_DOCS` builds it (`neutrino_api_docs`), with no
  warnings outside the tile world.
- **Other §2 findings.** Those about the site frame and the build page are fixed as well.
- **§6's last point.** Part 13's quote of brix's `draw_laser()` was checked against brix's
  source (ares/brix, `src/brix/game/view/view.cc`): it is the horizontal case, shortened, and
  `pulse()` is `beam_func` with the pulse's place from 0 to 1 in place of `seq`.

## 1. What most findings come from

Twelve engine changes made after the site's last update account for most of the findings.

| # | Change | Commit(s) | What it breaks or leaves out on the site |
|---|---|---|---|
| A | `layer_style::destination` is `optional<render_rect>`, `offset` is `render_delta`, `pivot` is `optional<render_delta>` (floats) | 7efcd5c5 | Snippets on 13 pages no longer compile: they assign a `rect` or `point` (§3). Prose that says layers land on whole units |
| B | Shapes, lines, polylines, fills and text take a `world_pos` / `world_bounds` through the camera | d43267b3 | Pages that say only pictures and sprites go through the camera, and recipes that convert by hand |
| C | `base_scene::world_under(layer, render_pos, camera)` | 4904757a | Pages that say "convert by hand" for a layer with its own size or destination |
| D | The CPU canvas (`indexed_canvas` / `rgba_canvas`, `WITH_TARGET(canvas)`, `WITH_PIXELS`, `present()`) and palettes (`ega/vga/cga_palette`, `palette_builder`, `from_vga6`) | 9c808317, 178966cd, be3afb50, 40678d44, c07a9c02 | No page covers them. Pages that send CPU pixels and palette effects to a streaming texture |
| E | Tutorial assets are found through `program_folder()` | a60b6fcd | Steps 2 and 3 show the removed `NEUTRINO_TUTORIAL_ASSET_DIR` code. The How-tos load from paths relative to the current folder |
| F | `line_style::offset`: how far into its dash pattern a line starts | c4a3ed66 | The marching-ants How-to is built on its absence |
| G | 136 built-in DOS fonts (`font::create(xlib_font / chen_font / cygraph_font / grafx_font / spx_font / pix2_font)`), `bios_font_rows` | 80e23a79, 45f84ead, 86b28e98 | text.md and the HUD How-to know only the three BIOS fonts |
| H | Scaled antialiased text is drawn again from its face at the scaled size, so it stays sharp | 4c2e12d1 | text.md's "use at_size, scaling blurs" and the HUD How-to's whole-scale advice |
| I | `frame_rate()`, `is_window_focused()`, `on_close_requested()` | b6e61e4a | Not on the window page or anywhere else |
| J | `clear(color)`; `clear()` clears whatever draws land on now | cdab98ed | layers.md and part 6 |
| K | The scene's result is the *scene canvas* (`canvas` now names the CPU type) | 8543934f | Parts 6 and 9 still say "canvas" |
| L | The transition's old picture is drawn again premultiplied, so a translucent clear shows darker (a known limit, left as is) | 6b78471e | scenes.md says it is drawn as `screenshot()` draws it. Two other pages miss the limit |

## 2. Site frame and Get started

**get-started/build.md**
- `:9-19` **high**, INCORRECT. "There is no package to install first". On Linux, SDL3's configure stops with a fatal error when neither the X11 nor the Wayland development packages are installed (`_deps/sdl3-src/cmake/macros.cmake:413-416`).
- `:79` **med**, INCORRECT. `NEUTRINO_NEUTRINO_BUILD_DOCS` "builds the Doxygen API reference". Nothing reads the option: there is no Doxyfile and no doxygen target.
- `:81` **med**, INCORRECT. `NEUTRINO_NEUTRINO_INSTALL` "enables the install rules". The repository has no `install()` at all.
- `:84-104` **med**, INCORRECT. "Adding it to your own build does not drag in its test suite". `CMakeLists.txt:161-162` always adds `games` and `demos` (IT, KE, Luxor, the demoscene gallery). Luxor always fetches doctest and builds `luxor_unittest`. `BUILD_TUTORIALS` is a plain `option(... ON)`.
- `:59-64` **med**, OBSOLETE. "KE looks for its data at a path hard-coded for the author's machine". Today `ke <data folder>` takes any folder (`games/ke/krypton_egg.cc:111-119`). IT and Luxor aren't mentioned.
- `:38-40` low, INCOMPLETE. The dependency list lacks utf8proc, a direct engine dependency since fa37a8f9, and Luxor's sinfl, 7-Zip, tinyobjloader and re2c/Lemon.
- `:44-57` low, INCOMPLETE. The list of programs lacks `neutrino_tutorials`, `simplex_starfield`, `simplex_intro`, `neutrino_demo_demoscene` and `neutrino_render_demo`. The tests are now several ctest suites.
- `:77` low. ENABLE_UI is also needed by the demoscene gallery.
- `:78` low. `BUILD_BENCHMARKS` does nothing: there are no benchmarks.

**get-started/what-is-neutrino.md**
- `:19-28` **med**, INCOMPLETE. The "What it gives you" table has no row for:
  - the canvas;
  - Simplex;
  - the file layer `fs/`;
  - the player's files;
  - the UI.

  The Application row lacks `frame_rate()`, `is_window_focused()`, `on_close_requested()` and `arguments()`. The Drawing row lacks fonts and palettes.
- `:41-42, 65` low. "Drawing is on SDL3's 2D renderer": a canvas draws on the CPU. The canvas is also a move-only owner.

**website/docusaurus.config.ts**
- `:114` **med**, BROKEN-LINK. The footer's API link is `pathname:///neutrino/api/`; the navbar (`:88`) has `/api/`. f4ee2e7e set baseUrl to `/` and fixed only the navbar.
- `:88` and every inline `pathname:///api/` link: **med**, UNSURE. Nothing produces an API site: no Doxyfile, and `.github/workflows/docs.yml` only builds the site. Whether one exists depends on the hosting, which is undecided.
- `:7-10` low, OBSOLETE. The comment says the GitHub Pages URL is the default; `url` is the workers.dev host.

**Section indexes**
- `tutorial/index.md:24-26` **med**. "Two tutorial tracks": tutorials/simplex (`simplex_starfield`, `simplex_intro`) has no page.
- `concepts/drawing/index.md:26, 51, 84` **med**. The target list lacks a canvas bound with `WITH_TARGET`. `:64` **med**: "pixels from the CPU → a streaming texture" should point to the canvas. `:8` low: a Simplex program draws through its own members, not the painter.
- `concepts/index.md:44-55` low. The "Planned" table lacks the file layer, the canvas and Simplex, and the owners list lacks the canvas.

## 3. Snippets that no longer compile

All from change A unless noted. The tutorial programs were fixed; the pages weren't.

| Page | Lines | Today |
|---|---|---|
| tutorial/drawing/08-shake-and-transitions.md | 102-103, 119, 123 (and 142, 146 use them) | `render_delta offset{jump(m_rng), jump(m_rng)}`; `optional<render_delta> pivot` (08_shake_and_transitions.cc:165, 173, 177) |
| tutorial/drawing/09-scrolling-layers.md | 108-113 | `.destination = to_render_rect(rect{...})` (09_scrolling_layers.cc:126-131) |
| tutorial/drawing/10-reflection-and-haze.md | 117, 141, 157 | `to_render_rect(rect{...})` (10_reflection_and_haze.cc:173, 188, 198) |
| tutorial/drawing/12-night-lake.md | 218-238, 263, 294, 298, 327, 330, 334, 359; prose 250, 371 | camera struct: `render_delta offset`, `render_pos pivot`, `const render_rect& dest`; `whole_screen = to_render_rect(screen)` (12_night_lake.cc:179, 323-343, 353, 376, 380, 553-561, 610) |
| tutorial/drawing/14-ui-panel.md | 139 | `render_rect{0, 0, map_view_width, map_view_height}` (14_ui_panel.cc:584) |
| tutorial/drawing/15-meshes-and-effects.md | 140 | `to_render_rect(desert_place)` (15_meshes_and_effects.cc:375) |
| concepts/drawing/layers.md | 195-196, 246, 250 (types stated at 219, 222, 225) | `destination` is `render_rect`; `offset` and `pivot` are `render_delta`. Line 195 can't compile with any type of `board` |
| concepts/drawing/compositor.md | 43, 127, 130 | `to_render_rect(...)`, as parts 9 and 10 |
| guides/an-arcade-games-picture.md | 100-104, 166-172 | `shake_offset()` should return a `render_delta` (KE: console_scene.cc:52) |
| guides/a-puzzle-games-picture.md | 56, 62, 64 | `.destination = to_render_rect(board_on_screen)` |
| howto/effects.md | 50-52; prose 94 | `offset = render_delta{...}`; "offset is a point: whole units" is wrong |
| howto/screens-and-transitions.md | 604, 606, 622 | `render_rect` destinations for split screen and picture-in-picture |
| howto/panels-and-menus.md | 321 | `s.pivot = render_delta{...}` |
| concepts/input.md | 259-261 | `scancode::space` → `key::space`: there is no `neutrino::scancode` |
| concepts/drawing/text.md | 13-21 | `title_scene` overrides only `render()`; `fixed_update` is pure virtual, so the class is abstract |

Steps 2 and 3 compile, but their `asset_path` differs from the programs' (change E):
- `tutorial/step-02-one-sprite.md:49-50, 74-89` **high**: should be `return program_folder() / "assets" / filename;` plus `#include <neutrino/program_folder.hh>` (02_one_sprite/main.cc:28, 53-57).
- `step-02:233` **high**: "CMake bakes the asset folder in (`NEUTRINO_TUTORIAL_ASSET_DIR`)". Today the build copies tutorials/assets beside the programs (tutorials/CMakeLists.txt:3-27).
- `tutorial/step-03-moving-with-keyboard.md:44-45, 81-96` **high**: the same as step 2 (03_keyboard_movement/main.cc:25, 62-66).

## 4. Page by page: the remaining findings

### Tutorials
- `step-01:186-187` low. The snippet's comment says NEUTRINO_MAIN expands to main/WinMain/SDL_main. The program's comment says it defines SDL's application callbacks (main.cc:165-166).
- `step-03:186` **med**. The snippet says "Step 4 introduces the real physics engine": there is no step 4, and the program's comment no longer says so.
- `step-03:12-13` low. "Arrow keys or WASD": A/D and the arrows run; W, Space and Up jump; S does nothing. (The Controls list at 510-511 is right.)
- `drawing/01:24, 326` low. No mention of the `world_pos` forms (B), or of a canvas as the target (D).
- `drawing/03:296` **med**, OBSOLETE. "Every primitive does not go through the camera" (B).
- `drawing/04:32-41` low. The "texture or layer" table lacks the canvas (D). `:133-140` low: the snippet drops the program's `if (m_minimap)`. `:147-152` low: `on_minimap` is used but its lambda isn't shown.
- `drawing/06:38` low. "[ canvas ]" in the diagram is the scene canvas (K). `:142, 209` low: `clear(color)` is missing (J).
- `drawing/08:158` low. "offset moves the layer in render units": fractions too (A).
- `drawing/09:121` **med**. The destination is floats; unset, a layer with its own size is stretched over the render area. `:146` low: "canvas" should be the scene canvas (K).
- `drawing/10:175` **med**, OBSOLETE. "A rect holds whole numbers, so the pieces land on whole units": only `source` is a `rect` (A).
- `drawing/13:251-255` low. The engine-side list lacks the world forms (B). `:293` low: no "on to part 14" link.
- `drawing/14:359` low. No "on to part 15" link.
- `drawing/16:149` low. The old picture's known limit is missing (L).

### Concepts
- `player-files.md:83-101` **med**, OBSOLETE. The `u8""` / utf8cpp / BOM advice for Windows paths: since cd3af415, narrow strings are UTF-8 (the `/utf-8` flag plus the code-page manifest). Exceptions: Windows older than 10 1903, MinGW, and a PRIVATE link (user_storage.hh:36-44). `:9-12` low: `program_folder()` for the game's own files (E).
- `the-frame.md:89-102` low. No `target_fps` / `vsync` and no `frame_rate()`. `:41-57` low: the global actions and Simplex's frame hook run before the steps.
- `window-and-pointer.md:14-16` **med**. "The calls below are all a game has": it lacks `is_window_focused()` and `frame_rate()` (I). **med**: no close request (`on_close_requested()`, Simplex too). `:100, 162` low: relative asset paths (E). `:68` low: Simplex's `set_fullscreen()`.
- `scenes.md:175-177` low, INCORRECT. The old picture is drawn "as screenshot() draws them": it is drawn premultiplied, and the screenshot is straight (L).
- `window-and-renderer-coordinates.md:221-225, 321, 323` **med**. `world_under` (C). `:289` low: the Simplex adapter binds no canvas; its screen is a CPU canvas shown by `present()`.
- `coordinate-spaces.md:403-406` **med**. `world_under` (C). `:48-54, 163-214` **med**: render space has the typed algebra too (`render_delta`, `render_rect`, `length`, `normalized`; coordinates.hh:183-255).
- `drawing/layers.md:81` **med**. `clear()` clears what draws land on now; `clear(color)` is missing (J).
- `drawing/camera.md:43` **high**, OBSOLETE. "The shape primitives do not take a world_pos" (B). `:158-169` **med**: "by hand", use `world_under` (C). `:180-186` **med**: `draw_text(world_pos)`.
- `drawing/text.md:30-37` **med**. The built-in DOS fonts and `bios_font_rows` are missing (G). `:42` **med**, OBSOLETE: "at_size rather than scaling, which blurs" (H). `:50-53` **med**: no `world_pos` form. `:74`: it now also throws on a non-finite scale and on a size the face can't be drawn at.
- `drawing/pictures-and-textures.md:11, 108, 175` **med-high**. CPU pixels only through a streaming texture (D). `:140` low: the texture pivot is a `render_delta` from the destination's top-left. `:161-168` low: `WITH_TARGET` takes a canvas, and a scope assigned one begun inside it takes over. `:183-192` low: `WITH_PIXELS` also locks a streaming texture.
- `drawing/painter.md:52-57` **med**. "Where a draw goes" lacks the canvas (D). `:222` **med**: no `draw_triangle` / `draw_triangle_fill`, whose corners are rounded (`:91`). `:165-176` low: `line_style::offset` (F).
- `drawing/shapes-and-lines.md:30-43` **med**. No triangles, and no `world_pos` / `world_bounds` forms (widths × zoom, at least 1 px). `:47, 87` low: line offset (F).
- `drawing/colour-and-blending.md` **med**. No palettes anywhere on the site (D).
- `drawing/scene-pictures-and-transitions.md:150` low. The old-picture limit (L). `:88` low: `copy_image`.

### Guides
- `planning-a-games-picture.md:113, 128` **med**. A plasma, fire or palette effect goes to "a streaming texture": today the canvas (D). `:97` low: `world_under` (C).
- `a-puzzle-games-picture.md:207, 228, 280` low. The canvas for per-pixel backgrounds (D).
- `a-strategy-maps-picture.md:122` **med**, OBSOLETE. "Shapes take render coordinates, so the overlays convert" (B). `:120` low: `world_under` (C).

### How-to
- `selection-and-overlays.md:192, 255` **high**, OBSOLETE. "line_style has no phase; the start of the path stands in for it": `line_style::dashed(dash, gap, offset)` exists, and c4a3ed66 added it for marching ants (F). `:59` **med**: "shapes take a render_rect, not a world position" (B). `:111` **med**: `world_under` (C). `:712` low: hitboxes and arrows take `world_pos`.
- `effects.md:516-603` **med**. Fire and palette cycling through a hand-built palette on a streaming texture: `indexed_canvas` and `palette_builder` ramps through stops (D).
- `screens-and-transitions.md:624-631` **med**. "Convert by hand" → `world_under(m_right_view, p, m_right)` (C). `:721` low, INCORRECT: `cpu_images` copies only atlases and fixed textures; a target texture still needs its restorer (texture_loss_policy.hh:27-30). `:477` low: relative asset path (E).
- `maps.md:490` **med**, INCORRECT. "A destination is a rect of whole units, so the fog sits up to a unit off": floats now (A). `:229` **med**: `world_under` (C). `:350-357, 508` **med**: city squares and range circles are one call at a `world_pos` (B). `:631-641` low: `palette_builder` instead of packing bytes by hand. `:52, 742` low: relative asset paths (E).
- `hud-and-text.md:20` low. The built-in DOS fonts (G). `:527, 716` low: whole scales matter only for bitmap fonts (H). `:400, 525-526` low: `draw_text(world_pos)` (B).
- `panels-and-menus.md:20` low. Relative asset path (E).

## 5. Features no page covers

Each absence was confirmed with grep over website/docs. The likely home is in brackets.
1. The CPU canvas: `lock` / `WITH_PIXELS`, `bind` / `WITH_TARGET(canvas)`, `present`, pixel modes [a new concepts/drawing page beside pictures-and-textures].
2. Palettes: `ega/vga/cga_palette`, `palette_builder`, `from_vga6`, `load_palette` [colour-and-blending or the canvas page].
3. The file layer `fs/`: `directory::open` / `make()` / `builder`, `file`, `file_stream`, `name_pattern`, `match` (docs/archive/fs.md is the guide in the repo) [a new concept page beside player-files].
4. `program_folder()` [player-files or the build page, and steps 2-3].
5. Simplex: its CPU screen, palette calls, `set_true_color`, `set_fullscreen` / `set_vsync` / `set_scale`, pixel modes; only passing mentions in input.md and window-and-renderer-coordinates.md [its own concept page and a tutorial track for tutorials/simplex].
6. `frame_rate()`, `is_window_focused()`, `on_close_requested()`, `arguments()`, the gamepad connected / disconnected hooks [window-and-pointer, the-frame].
7. `random.hh` (`random_generator`, `between`, `unit`, `chance`, `normal`, `seed`): used in the effects How-to and the arcade guide, never explained [the-frame, under determinism].
8. The built-in DOS fonts and `bios_font_rows` [text.md].
9. `draw_triangle` / `draw_triangle_fill`, `copy_image`, `make_bitmask(image, rect)` [shapes-and-lines, pictures-and-textures].
10. Audio (including `pc_speaker`), physics and tile worlds: only in the "Planned" table. The UI has no concept page, only tutorial part 14 and a section of layers.md.

## 6. Not verifiable from the repository

- The How-to pages' programs aren't in the repository (no `health_bar_scene`, `minimap_scene`, `coasts_scene`, ...), and neither is anything that makes the 21 screenshots under `static/img/howto/`. Their snippets could be checked only against the headers; the screenshots can't be made again.
- The screenshots date from 12-20, before onyx_font's BIOS glyphs became IBM's (12-29), so the text in them may show the old glyph shapes. The pixels weren't compared.
- Part 13 quotes brix's `draw_laser()`; brix's source wasn't found.

## 7. Checked, no findings

sprites.md, meshes-and-effects.md, drawing parts 2, 5, 7 and 11, howto/index.md (46 anchors), tutorial/drawing/index.md, the home page and sidebars.ts (all 54 pages listed, every id resolves).
