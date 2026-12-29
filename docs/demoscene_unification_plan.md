# Demoscene unification plan

Status: U1–U5 decided by the user on 2026-12-29, each as recommended: the ports' frames stay
exact, one `screen_effect` over display presets, neutrino names for the ported APIs, and the
gallery's own effects may change frames after the user has looked. U6–U8 take my recommendation
unless the user says otherwise. U9 and U10 were decided as recommended the same day: a CEL
codec goes into onyx_image, and the ports' rules become iterators with euler's interface in
`raster/`. Nothing is implemented yet. Paths are relative to
`demos/demoscene/`.

The gallery works: 58 cards and 169 effect classes, all 174 test cases passing. The code, though,
is still a pile of ports, each written the way its own framework was. There are nine base
classes, four palette setters with three colour scalings, a dozen named pixel plotters, and
libraries grouped by where the code came from rather than by what it does. This plan makes the
code read as one program written for neutrino, step by step, without changing the frames.

## 1. Already decided

- **The ports are the programs.** Each port's frames are its program's frames, checked by hashes
  from reference runs: Bas's programs built with BP7 in an emulated PC, RETRO's and Gardhage's
  from their sources on a fixed clock, Turpeau's at 70 Hz. Where C leaves a result undefined, the
  port gives what the x86 build gave. RETRO's pipeline is ported faithfully, and RETRO's Gouraud
  fill is the shared one (I1/I2). Source: `docs/demoscene_plan.md`.
- **The reference runs cannot be repeated.** The emulator trees were deleted with the scratch
  directory. A port frame that changes can no longer be checked against its program, only looked
  at.
- **One program, one source file.** A card with several programs is a directory under `effects/`
  with a source for each, registered through `variants_effect`; Space cycles the variants
  (decided 12-28).
- **Pleasant duplicates stay.** Several plasmas and starfields are kept as variants or modes, so
  this plan merges code, not cards (decided 12-28).
- **Bas's base sits on the mode-13h base** (M2). `text_mode_canvas` lives in the demos only
  (12-28).
- **Demo tests live in `tests/`** (12-28).
- **Engine rule:** a capability that is general goes into neutrino, not into the demos. The
  engine's indexed canvas (`canvas<K>`, with `WITH_PIXELS`, `present(rect)` and the palette
  calls) is the drawing surface. The demoscene gallery was its first client.

## 2. What the review found

Three read-only surveys covered the gallery's own effects, the bases and libraries, and the
copies inside the ports. The key findings were spot-checked against the code.

### 2.1 Nine bases, one frame loop written five times

| Base | Screen | Rate | Palette setter | Children |
|---|---|---|---|---|
| `mode13h_program` | `std::array` 320x200 `virtual_screen()` | 70 | `set_dac`, 6 bits, masked | 10 + Bas |
| `bas_program` | mode 13h's | 70 | `setrgb`, 6 bits, with a shadow copy | 24 |
| `retro_program` | `std::array` 320x240 `framebuffer()` | 60 | `set_color(r, g, b)`, 8 bits | 27 |
| `oldskewlish_program` | `std::array` 320x200 `backbuffer()` | 70 or 60 | `set_color(0xRRGGBB)` | 14 + dweets |
| `dwitter_program` | oldskewlish's, through `fill_rect` | 70 | grey ramp | 27 |
| `table_plasma` | `memory(x, y)` text cells, 320x400 | 70 | `set_dac`, not masked | 3 |
| `retrace_scroller` | `text_mode_canvas` `screen()` | 70 | the text DAC | 9 |
| `copper_stretcher` | the canvas itself `canvas()` | dt | 8-bit ramps | 1 |
| `variants_effect` | (a container) | | | 24 cards |

- `mode13h`, `retro`, `oldskewlish` and `table_plasma` each own a buffer and a `retrace_clock`.
  Each frame they run N frames, copy the buffer into an `indexed_canvas` and present it:
  `mode13h_program.cc:30-48`, `retro_program.cc:22-41`, `oldskewlish_program.cc:65-81`,
  `plasma/table_plasma.cc:36-53`.
- Eight more ports write the same loop by hand: `copper/color_mix_copper`,
  `copper/growing_bands_copper`, `palette_fades/copper_fade_in`, `dot_flag/logo_smear`,
  `plasma/mode_q_plasma`, `stretch_scroll/credits_roll`, `spiral_twister/spiral_scroller` and
  `spiral_twister/amiga_spiral_scroller`.
- The same `before_frame {clear, keep}` enum appears twice. Screen-size constants are defined in
  seven places.
- Three ways of counting time: RETRO's `frame(double deltatime)` (0 on the first frame, then
  1/60); oldskewlish's `time()`/`time_step()` in milliseconds; Bas's simulated time of day.

### 2.2 Palettes

- The palette is set four ways (above), and raw `set_palette_color` is called from 54 files.
- 6-bit values are scaled two ways: `from_vga6` maps 63 to 255, while RETRO's
  `RETRO_Set6bitPalette` copies use `<<2` and map 63 to 252. The hashes are of RGB pixels, so
  each port must keep its own scaling.
- Copies:
  - 12 ports write a 0xRRGGBB vector into the palette.
  - 5 shift a picture's 8-bit palette down to 6 bits.
  - 4 install `bas_logo::palette()` through `setrgb`.
  - 4 share the plasma's four-way mirrored ramp.
  - The fire gradient is byte-identical in `fire/gardhage_fire.cc:52-61` and
    `fire/firelogo.cc:75-84`.
  - Grey ramps appear 7 times.
  - Fades are implemented 6 ways: the engine's, Bas's `u_pal`, oldskewlish's,
    `palette_fades/picture_fade`, `palette_fades/xfade`, and a `fade_palette_time` that is
    byte-identical in `plasma/palette_fade_plasma` and `tunnel/bent_wormhole`.

### 2.3 Pixels

- Six names for the screen buffer: `virtual_screen()`, `framebuffer()`, `backbuffer()`,
  `memory(x, y)`, `canvas()` and `screen()`. Locally, ports alias it as `screen` (45 places),
  `video` (9), `buffer` (4), `fb` (3), `virscr` and `vidptr`.
- Named single-pixel writers:
  - in the libraries: `retro_gfx::put_pixel`, plus plot lambdas in `oldskewlish_gfx` and
    `bas_3d`;
  - in the ports: `bounce/jelly_ball` (`plot`, `plot4`, `fill4`), `wormhole/dot_wormhole`
    (`drawpolar`), `dypp/word_scroll` (`put_word`), and `put` lambdas in `plasma/checker_plasma`,
    `spiral_twister/twist_scroller` and `lissajous/knot_splats`.
- Clip tests are written by hand at 16 sites in 14 files. Raw `screen[y * 320 + x]` writes are
  everywhere.
- Magic screen numbers (320, 200, 319, 199) appear in about 25 ports. Fixed centres (160/100,
  160/120) appear in 21.

### 2.4 Libraries grouped by origin, with concepts repeated

The libraries are named for where the code came from: `retro_*` (10 files), `bas_*` (5),
`oldskewlish_*` (2), plus `text_mode_canvas`, `tunnel_texture`, `turbo_pascal_real` and
`x86_conversion`. The same concept is implemented several times:

| Concept | Implementations |
|---|---|
| Line | RETRO's `walk_line`, u_vga's `vga_line` (16-bit offset wrap), `stars/trail_stars`'s own, two gallery lambdas (additive, max), and the engine's |
| Polygon fill | `retro_poly` (11 fills on one edge walk), `bas_3d::polygon`, `shaded_solids/solid_fills` (2), and 5 rasterisers in the gallery's own effects |
| Rotate/project | `bas_3d`, inlined in 6 shaded_solids ports with their own tables; `retro_model`, inlined in `bobs/glowing_torus` and `stars/tumbling_stars`; plus 13 quaternion blocks in the gallery's own effects |
| Depth sort | `bas_3d::quicksort` with mean depth, copied 8 times; `retro_model::sort_faces`; 5 painter's sorts in the gallery |
| Sine tables | about 25 in 22 ports and 10 in the gallery's own effects; the u_3d table (`lround(sin·128)`) is copied 6 times beside `bas_3d::stab` |
| Blur, decay | `retro_gfx::blur_4/8`, `trail_stars`, `fire/taller_fire` (3 loops), `fire/fired_cube`'s `fadeout`, and 8 decay passes in the gallery's own effects (2 of them identical SSE2) |
| Sprites, blits | Bas's `putsprite`/`putback`, oldskewlish's `draw_image`/`draw_sprite`/`add_image`, `sprites/ring_sprites`'s own, and the additive bobs in 2 ports |
| Glyphs | `retro_font`, `rom_font` with the bit test `(font[g + row] << col) & 0x80` repeated in 17 files (6 of them full string writers), and `text_mask` + `draw_point` loops in 5 gallery effects |
| Random | Turbo Pascal's LCG, glibc's `rand` (`retro_random`), `neutrino::random_generator` (5), a xorshift (`fractal_landscape_effect`), a hash (`pixelate_effect`) |
| Meshes | cube ×3, hexagon ×3, L4A ×2, triangulated cube ×2, `object_mesh` ×2 |
| Pictures | `decode_indexed_picture` reads BOTS.PCX and GFXFX2.PCX through the engine's `load_image` (onyx_image); `load_retro_image` is a second PCX decoder written by hand, for mask_effect's five maps; `decode_cel` reads GFXFX2.CEL, a format onyx_image lacks; three picture structs (`indexed_picture`, `retro_image`, `oldskewlish_gfx::image`) |
| Vectors | `struct point`/`star {x, y, z}` ×5, RETRO's `vertex {rx, ry, rz, sx, sy}`, `oldskewlish_gfx::color3`, RETRO's float matrix in `retro_model` and inlined twice, beside euler's types in the 25 files of the gallery's own effects |

### 2.5 Sibling copies

- **The five RETRO cubes** (flat, flat-shaded, Gouraud, hidden-line, Phong) differ only in palette
  and render call. Ten RETRO-cube ports carry the same `m_ax/m_ay/m_az` advance, rotate and
  project.
- **Sprites:** `sprites/ball_sprites` and `sprites/solid_sprites` are near-identical: the same
  tables, background, and move/restore/draw/flip loop.
- **Text-mode scrollers:**
  - `text_mode/bump_scroller` and `text_mode/glyph_sine_scroller` share their text, sine,
    redefined glyphs and shift.
  - `big` ↔ `huge`, `smooth` ↔ `band` and `oldy` ↔ `thedraw` are close pairs.
- **Twelve column-fed scrollers** in dypp/ and text_mode/ take a font column in at the edge and
  shift the row.
- **Mode-13h 3D:** 10 ports keep byte-angle triples, 8 copy the mean depth plus quicksort, and 13
  hard-code the centre.
- **Keys:** 15 ports override `update()` to read keys and then call the base. The bases have three
  different key hooks: `retrace_scroller::keys`, `copper_stretcher::step` and Bas's
  `keypressed`/`waitkey`.

### 2.6 The gallery's own effects

There are 46 effects that run on dt and draw on an `indexed_canvas`; `rotate3d_effect` and
`stars/warp_starfield` draw straight into the viewport with the painter. They use the engine the
way the engine intends, but each one copies the same helpers:

- the quaternion spin from `m_angular_velocity`, with its arrow and W/S keys: 13 identical blocks;
- the inline perspective `160 + x·zoom/z`: 12 copies; the hoisted `to_matrix3`: 5; the painter's
  sort: 5;
- a decay pass over the canvas: 8;
- filled circles by hand, although the canvas has `draw_circle_fill`: 7;
- a theme `switch` of piecewise 8-bit ramps in nearly every effect, with the "Solar" ramp in 9;
- three RNG kinds, and two text writers built from `text_mask` and `draw_point`.

### 2.7 Names and style

- **Pascal names are the API.** Bas's units, `bas_program`, keep 25 Pascal names: `setrgb`,
  `cls`, `flip`, `putsprite`, `putback`, `movesprabs`, `vga_fill`, `scalepic`, `setpal`,
  `cyclepal`, `fadeup`, `vretrace`, `keypressed`, `waitkey` and others. `sprite_rec` keeps the
  misspelled `transparant`.
- **Pascal habits in the ports:** locals such as `nofsprites`, `idxarr1`, `bckscr`, `sctr`,
  `divd`, `polyz` and `pind`; 1-based loops; arrays with an unused element 0.
- **Two code styles.**
  - The 132 port and library files write `static_cast <std::uint8_t>`, as neutrino does (958 to 71
    in `include/` and `src/`).
  - The 50 files of the gallery's own effects write `static_cast<uint8_t>`.

## 3. Target shape

### 3.1 One screen type

`screen` holds a program's screen memory: palette indices, row after row with no padding, plus
the palette and the indexed canvas that presents it.

- Its names copy `indexed_canvas` and `canvas_lock` wherever the operation is the same: `size()`,
  `width()`, `height()`, `clear(c)`, `draw_point(x, y, c)` (clipped), `get_index(x, y)`, `row(y)`
  and `set_palette_color(i, color)`.
- It adds `pixels()` for the programs whose code indexes the screen as one array. `fired_cube`'s
  `i + 318`, `i + 640` taps and u_vga's 16-bit offsets depend on that.
- `set_dac_color(i, r, g, b)` takes 6 bits, scaled as the display scales them. The name is
  `text_mode_canvas`'s.
- `present(viewport)` stretches, or letterboxes for a 4:3 display, as `text_mode_canvas::present`
  does.
- A `display` preset makes it: mode 13h, RETRO's 320x240, Mode Q 256x256, 640x480, and the
  plasma's 320x400. A preset gives the size, the retrace rate, the starting palette, the 6-bit
  scaling, and whether a frame starts clear or keeps the last one.

Afterwards there is one pixel API. `draw_point` writes a single clipped pixel; `row(y)` and
`pixels()` serve loops. Every named plotter, every hand-written clip test and the six buffer
names go away.

A screen that is the locked canvas itself was considered and set aside. The canvas promises
rows, not one contiguous array, and Bas's 64 KiB offset wrap needs contiguous memory. Copying
64,000 bytes at 70 Hz costs nothing.

### 3.2 One retrace-driven base

`screen_effect` owns a `screen` made from a display preset, plus the `retrace_clock`.

- `update()` calls `keys(in)` once, then `frame()` once for each retrace owed. `render()` presents
  the screen.
- The frame's time is given in one form: the retrace count and the rate. Each family's own time,
  RETRO's `deltatime` and oldskewlish's milliseconds, comes from a small helper that does the same
  arithmetic the old base did, so the frames stay bit-exact.

Text-mode programs use the same clock and keys over a `text_mode_canvas`. Either the base is a
class template over the two screens, or there are two thin classes; step 1's review picks one.

What happens to each of today's bases:

- `mode13h_program`, `retro_program`, `oldskewlish_program`, `table_plasma` (as a base),
  `retrace_scroller` (as a base) and the eight hand-written loops all become display presets on
  this base.
- The scrollers' `shift_left` and `next_char`, and the plasma's cell writer, become free
  functions.
- Two layers remain, because each is the language its programs were written in:
  - **The Turbo Pascal layer**, today's `bas_program`: a coroutine resumed each retrace, so
    Bas's `repeat … vretrace … until keypressed` loops still read as he wrote them. Its runtime
    (the LCG, `randomize` from the simulated clock, the key buffer, Real rounding) moves to
    `runtime/turbo_pascal`.
  - **The dweet layer**, today's `dwitter_program`: `S`, `C`, `T`, `x.fillRect` and the globals
    `a..z`. A dweet card shows the dweet, and the code reads as the dweet does.

### 3.3 One palette API

- Two setters cover every port: `set_palette_color(i, neutrino::color)` and
  `set_dac_color(i, r6, g6, b6)`. `setrgb`, `set_dac`, `set_color(r, g, b)` and
  `set_color(0xRRGGBB)` go away.
- 0xRRGGBB tables become `neutrino::color` tables or `palette_builder` calls.
- The repeated ramps are written once each, where their bytes match: the fire gradient, the
  plasma's four-way mirror, the grey ramps, the `bas_logo` install, the 8-to-6-bit picture shift
  and `fade_palette_time`.
- Fades go to the engine's `fade_palette` where the pixels match. Bas's `u_pal` integer fades
  and oldskewlish's `IntLerp` fades stay where they don't, named by what they do.

### 3.4 Libraries by concept

```text
demos/demoscene/
  gallery/    effect_base, variants_effect, effects registry, gallery_scene, launcher
  screen/     screen, display presets, screen_effect, retrace_clock, palette helpers and fades
  raster/     lines, polygon fills (one edge walker), sprites and blits, blur and decay, scrolls
  geometry/   sine tables, 3D rotate/project/sort, meshes, retro_model
  text/       text_mode_canvas, ROM fonts and glyph access, glyph writers, retro_font
  runtime/    turbo_pascal (Real, random, clock, keys, retrace_task), glibc random, x86 conversion
  assets/     pictures (bas_pictures, retro_image, bas_logo, tunnel_texture, retro_assets) + files
  effects/    as today: a directory per card with several programs, a source per program
```

- **Identical copies merge.** That covers, among others, the u_3d tables, the meshes, the mean
  depth sort, the fire gradient, the ball and solid sprite loop, and the glyph bit test (as one
  `glyph` accessor).
- **Variants are named by their rule.** Where exactness forces a separate implementation, its name
  says what differs, and its doc comment names the program it reproduces. Examples:
  - `draw_line`: RETRO's, which skips the steps that fall off the screen.
  - `draw_line_wrapped`: u_vga's, whose offset wraps at 64 KiB.
  - `polygon_filler`: one edge walk, with a clip range and a "keep the row ends" option for the
    Marius Ellen fills.
- **The ports call these functions** instead of their local copies.

### 3.5 The gallery's own effects

- **They stay on the canvas and on dt.** They already use the engine the intended way.
- **They share helpers:** `spin` (the orientation, its angular velocity and its keys), a
  perspective projection, the painter's sort, one decay pass, and a theme table built with
  `palette_builder`.
- **Engine primitives replace the hand-written loops:** `draw_circle_fill`, `draw_text`,
  `fill_polygon` and `random_generator`. Those pixels change (decision U5).
- **A style pass** brings the 50 files to neutrino's style.

### 3.6 Pictures through onyx_image

The engine's `load_image` is onyx_image, so every picture loads through it into one picture type.

- **mask_effect's maps.** Its five PCX maps are standard files: 8 bits, one plane, no row
  padding, the palette marker. onyx_image copies their palette bytes as stored, so it gives the
  bytes `load_retro_image` gives. That decoder, `retro_image` and their tests go away; the mask
  card's hashes prove the switch.
- **GFXFX2.CEL.** onyx_image has no Autodesk Animator CEL/PIC codec. Adding one upstream (U9)
  lets `decode_cel` go too. Its 6-bit palette must come out bit-replicated, `(v << 2) | (v >> 4)`,
  as `from_vga6` gives it, or the card's frames change.
- **Not pictures.** `pascal_bytes` stays: it reads Bas's EXPLORER.INC, a Pascal source the card
  ships as it is, not an image file.

### 3.7 Math through euler

euler gives the types and the math wherever a port's arithmetic stays the same.

- **Types.** The ad-hoc structs (§2.4 "Vectors") become `euler::vec2/vec3` for float data, with
  `neutrino::point` or euler's integer vectors for integer coordinates.
- **Float math.** RETRO's matrix rotate and project, the inlined copies in `bobs/glowing_torus`
  and `stars/tumbling_stars`, and oldskewlish's float colours and particles move to euler's
  `matrix`/`vec3` operations. Each site is checked by its hashes. Where euler's operations are
  not the same arithmetic in the same order, the hash changes, and the site keeps its own code.
- **What stays as the programs computed it** (U1): Bas's integer u_3d math (tables of
  `lround(sin·128)`, `/ 128`, 16-bit wraps), the Turbo Pascal Real, julia_zoom's x87
  `long double`, the x86 conversions, and the programs' random sequences (Turbo Pascal's LCG,
  glibc's `rand`).
- **The gallery's own effects** (U5) take euler freely:
  - the shared `spin` on `euler::quaternion` and `to_matrix3`;
  - the perspective on `euler::projective3` or a helper over it;
  - `mix`, `saturate`, `fract` and `lerp` in place of hand-written forms;
  - euler's DDA iterators (`line_iterator`, `circle_iterator`, `filled_circle_iterator`,
    `ellipse_iterator`) in place of the hand-written Bresenhams and circle loops, and wherever
    an effect does its own work per pixel, as the additive and max lines do. Plain drawing goes
    to the canvas's primitives.

### 3.8 euler's DDA and the ports' rasterisers

euler's iterators draw different pixels from every port rasteriser on most lines and circles.
A brute-force comparison covered every line with both ends in [-12, 12]² (390,625 lines) and
circles of radius 0 to 60:

| The port's rasteriser | Lines euler draws the same |
|---|---|
| RETRO's `walk_line` (`retro_gfx`) | 140,001 (36%) |
| Bas's u_vga `vga_line` (`bas_3d`) | 59,009 (15%) |
| oldskewlish's `DrawLine` (`stars/trail_stars`) | 262,417 (67%) |

Circles of radius 0 to 60 agree no better: euler's outline matches oldskewlish's for 18 radii, and
its filled circle for 1.

The rules differ for these reasons:

- euler's `line_iterator` is the symmetric Bresenham, with strict `>`/`<` tie tests.
- oldskewlish's line is Zingl's form, which steps on ties (`>=`/`<=`).
- RETRO's walk counts both ends in its lengths. Its minor axis steps at
  ⌊k·(m + 1)/(M + 1)⌋, a different slope from Bresenham's, not just a different tie rule.
- u_vga's line has its own error term. Its steep branch moves down before it plots, so it ends a
  row below the end it was given.
- euler's circles come from each row's exact half-width. oldskewlish's come from the
  `3 - 2r` decision.

The three port line rules also disagree with one another (RETRO's and oldskewlish's agree on 24%
of the lines). Under U1, euler's iterators therefore replace hand-written rasterisers only in
the gallery's own effects. For the ports, decision U10 picks between:

- (a) the rules stay in `raster/`, each written as an iterator with euler's interface
  (`for (auto p : …_pixels(a, b))`, `dda_sentinel`), so all the demos' drawing loops read one
  way; or
- (b) euler's DDA gains the general rules as options, the ports use euler with the rule named,
  and only u_vga's quirk stays in the demos. The general rules are the tie rule of Zingl's form
  and the inclusive-length DDA.

Either way, RETRO's walk needs a clip that keeps the unclipped line's pixels. It skips the steps
that are off the screen, carrying the error term across them, so lines whose ends land far off
the screen near RETRO's eye plane still end. Clipping the endpoints and walking again from
there would draw other pixels.

## 4. Decisions for the user

| # | Question | Options | Recommendation (U1–U5, U9, U10: decided as recommended) |
|---|---|---|---|
| U1 | May the ports' frames change? | (a) no: every port hash stays as it is, so the whole plan is a refactor the tests prove; (b) yes, where an engine primitive comes close, checked by eye | **(a)**: the references cannot be repeated (§1), and the hashes are the only proof the ports are still the programs |
| U2 | The base's shape | (a) one base over display presets; (b) no base: each effect owns a screen and a clock as members; (c) keep a base per origin and share their insides | **(a)**: it removes the five loops and the eight hand-written ones; (b) repeats the update/render boilerplate in about 120 classes |
| U3 | The base's name | (a) `screen_effect`; (b) `retrace_effect`; (c) keep `*_program` | **(a)**: it says what it holds and has the suffix of `effect_base`/`variants_effect` |
| U4 | The ported APIs' names (Bas's units, RETRO, oldskewlish) | (a) neutrino names, the original name in the doc comment; (b) keep the originals | **(a)**, using the canvas's names where the operation is the same (`set_palette`, `cycle_palette`, `fade_palette`, `clear`, `draw_point`); names settled at step 3's review |
| U5 | May the gallery's own effects' frames change when their hand-written loops become engine primitives? | (a) yes: re-record their hashes after you look; (b) no: exact helpers only | **(a)**: they have no program to match, and the engine primitive is the point |
| U6 | Library layout | (a) by concept (§3.4); (b) by origin: `bas/`, `retro/`, `oldskewlish/` | **(a)**: grouping by origin is the "pile of ports" |
| U7 | The dweets' JS shortcuts | (a) keep them on the dweet layer; (b) rewrite the dweets in neutrino calls | **(a)**: a dweet card shows the dweet |
| U8 | The defects below | (a) fix them first, in their own commit; (b) fold them into the steps | **(a)** |
| U9 | GFXFX2.CEL | (a) add an Autodesk Animator CEL/PIC codec to onyx_image, tested there, its 6-bit palette bit-replicated; (b) keep `decode_cel` in the demos | **(a)**: a picture format belongs in the image library, beside the C64, Atari and Amiga ones |
| U10 | The ports' line and circle rules (§3.8) | (a) iterators with euler's interface in `raster/`; (b) options in euler's DDA, u_vga's quirk in the demos | **(a)**: one rule per shape keeps euler general; the ports' rules are what their programs did, not better lines |

## 5. Steps

Every step ends with the debug demoscene suite passing and every port hash unchanged.
Mutation runs then break each newly shared function and check that its users' hashes fail. The
release suite runs when a step touches optimised arithmetic, such as the SSE2 decay or the float
time helpers. There is one commit per step. The tests' probe classes follow the API; the hashes
do not change.

1. **Screen and base.**
   - Add `screen`, the display presets and `screen_effect`.
   - Move the children of `mode13h_program` (10), `retro_program` (27), `oldskewlish_program`
     (14) and `table_plasma` (3), the 9 scrollers, the 3 text-mode coppers and the 8
     hand-written loops onto it.
   - Rebase the Turbo Pascal and dweet layers on it.
   - Delete the old bases. About 80 files, mostly mechanical.
2. **Palettes.**
   - Reduce to the two setters.
   - Turn 0xRRGGBB tables into colours.
   - Write the shared ramps and fades once each.
3. **The Turbo Pascal layer.**
   - Give the Bas API neutrino names and turn `sprite_rec` into `sprite`.
   - Move the runtime to `runtime/`.
   - Make 1-based arrays and loops 0-based where the index is not part of the arithmetic, and
     rename the Pascal-style locals. 24 ports plus the layer.
4. **Libraries by concept.**
   - Create the directories.
   - Merge the identical copies and name the remaining variants by their rule.
   - Point the ports at the shared functions. About 60 port files.
   - Load every picture through `load_image` into one picture type (§3.6). The CEL codec, if
     U9 (a), lands in onyx_image first, tested and pushed there.
   - Move the ports' vector structs and float math to euler where the hashes stay (§3.7).
5. **The ports' own code.**
   - Replace magic sizes and centres with the screen's size.
   - Turn hand-written clip-and-plot into `draw_point`.
   - Move the keys onto the `keys()` hook.
   - Replace the RETRO-cube and mode-13h-3D boilerplate with the shared helpers.
6. **The gallery's own effects.**
   - Add the shared helpers.
   - Replace hand-written loops with engine primitives (U5).
   - Do the style pass.
7. **Docs.**
   - Add a "how a port is written" section to `demos/demoscene/README.md`.
   - Point `docs/demoscene_plan.md` at the new layout. The website is left for its own cycle.

## 6. Defects found by the review

These are fixed on their own, before step 1 (U8). Only the last one changes frames, and only the
gallery's own.

- **`water_effect.cc`:**
  - The rain timer is a function-local `static` (`:197`), shared by every instance and not reset
    by R.
  - The hint says "Up/Down: Viscosity" (`:302`), but the code reads W/S (`:228-229`).
- **`pixelate_effect.cc`:** "Up/Down: Block Size" (`:607`) sets `m_manual_size`
  (`:209`, `:212`), which nothing reads.
- **`stars/warp_starfield.cc`:** a respawned star's first streak starts from a point projected at
  focal length 250 about a fixed (320, 200) (`:74-76`). Drawing uses 260 about the viewport's
  centre (`:116-118`).
- **`julia/realtime_julia.cc:152-155`:** the palette timer is reset to 0 instead of having 0.02
  subtracted. On the 120 Hz tick the palette cycles 40 times a second, not 50.
- **euler (upstream):** `dda::rectangle<T>::clip_line`, the Cohen–Sutherland clip its comment
  names and `dda.hh`'s example calls, is declared but defined nowhere. So the clipped
  `line_iterator` constructor fails to link (`undefined reference`). `line_iterator<int>` has no
  clipped constructor, so the generic template's integer branch is never reached. Fixed in euler
  06464bc (pushed): `clip_line` is defined (Liang–Barsky, edges included, ends kept inside),
  `line_iterator<int>` takes a clip rectangle, and the module's doc names what exists. It is
  tested, with mutations, in GCC Debug and clang-18 Release.
- **Simulation in `render()`:**
  - `water_effect`'s wave step and the decay passes of `attractors`, `dotmorph`, `linedance`,
    `wavy_ribbon`, `dots_wave`, `phosphor_lissajous` and `radar_sweep` run once per displayed
    frame, so their speed follows the display's rate (60 Hz, 144 Hz).
  - Moving them into `update()` puts them on the fixed tick. It changes these effects' hashes,
    which are their own.

## 7. Not in this plan

- **Cards stay as they are.** None are merged, dropped or added.
- **The engine is unchanged.** Nothing new is needed; onyx_image gets a codec only under U9
  (a). `retrace_clock` would be the one candidate for neutrino, but after step 1 it has a
  single user.
- **The `make_*` factories stay.** Each of the 84 is a one-line function that lets a class stay
  in its source's anonymous namespace.
