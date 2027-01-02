# Demoscene unification plan

Status: U1–U5 decided by the user on 2026-12-29, each as recommended: the ports' frames stay
exact, one `screen_effect` over display presets, neutrino names for the ported APIs, and the
gallery's own effects may change frames after the user has looked. U6–U8 take my recommendation
unless the user says otherwise. U9 and U10 were decided as recommended the same day: a CEL
codec goes into onyx_image, and the ports' rules become iterators with euler's interface in
`raster/`. A second review the same day had one aim: every demo calls the same function for
the same concept, and euler is used wherever it fits. Its findings are §2.8, the catalogue of
shared functions (§3.9), the list of euler's uses (§3.10) and the new defects in §6. The user
decided U12–U14 as recommended the same day: a `canvas_effect` base for the own effects, the
engine's gradient and font rows (not `uniform`), and euler's additions with both `lerp`
formulas documented. For U11 the user chose one name for both scales: `set_palette_color`,
overloaded on `color` (8 bits) and `dac_color` (6 bits). §6 is fixed, and every step of §5,
0 to 7, is done (2026-12-30); from step 4 on the user asked for the rest to be decided without
asking, and each such decision is recorded with its step. Paths are relative to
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
  fill is the shared one (I1/I2). Source: `docs/archive/demoscene_plan.md`.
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
copies inside the ports. The key findings were spot-checked against the code. §2.1–2.7 are
their findings. §2.8 is the second review, which read every source in full.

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

### 2.8 The second review: one function per concept, and euler

Six reviewers read all 277 sources (36,000 lines) in full. Each had euler's API and the
engine's at hand, and named one shared function, or one euler function, for every repeated
concept. Each finding has a class:

- **exact:** the same arithmetic in the same order, so the port's hashes cannot change;
- **hash:** probably the same pixels, but only the hashes can tell;
- **own:** a gallery-own effect, whose frames may change (U5);
- **no:** it would change a port's frames.

| Findings | Rows | exact | hash | own | no |
|---|---|---|---|---|---|
| A concept that another file, a shared header, the engine or euler already has | 515 | 335 | 3 | 166 | 11 |
| A place for euler's types or functions | 465 | 98 | 36 | 263 | 64 |

The reviewers listed 60 defects as well, 6 of them already in §6. §6 now lists them all.

What the review found:

- **Most copies in the ports can merge with their frames unchanged.** Two thirds of the findings
  are exact. Among them:
  - the u_3d tables, the meshes and the mean-depth sort;
  - Bas's four fades, which are one formula, `a + (b − a)·k / 64`;
  - the glyph bit test (20 files) and the font-column feeds;
  - 14 hand-written loops that copy a 0xRRGGBB table into the palette;
  - the RETRO-cube boilerplate.
- **One sine-table builder serves the ports.** Every order in which the ports write
  `2kπ·i / n` gives the doubles of `double(2·k·i)·π / n`: seven orders were checked, over
  131,072 angles each. The one order that differs, `i·π·2k`, appears in no port. §3.9 lists
  the four tables whose angles are other doubles.
- **euler fits the ports mostly as types.** The 98 exact sites are storage (`vec2`, `vec3`,
  points, matrices) and plain arithmetic (`length`, `dot`, `cross`, `clamp`).
  - RETRO's rotation matrix and raycast_tunnel's camera are euler's rotation products, term for
    term, so they are worth a hash check.
  - Bas's integer pipeline, the Pascal `mod`, lerps that round differently from euler's `mix`,
    and the ports' rasterisers cannot move.
- **The gallery's own effects take most of the rest:** 263 of the euler sites and 166 helpers.
  All 46 repeat the same base class's worth of members, keys and theme switches.
- **Gaps.** euler lacks three things the demos need, and the engine has three gaps (§3.10,
  U13, U14).
- **§3.1 was wrong twice.** `text_mode_canvas::set_dac_color` takes an 8-bit colour, not 6
  bits, and the letterbox is `retro_program`'s, not `text_mode_canvas`'s. Both are corrected
  there.

## 3. Target shape

### 3.1 One screen type

`screen` holds a program's screen memory: palette indices, row after row with no padding, plus
the palette and the indexed canvas that presents it.

- Its names copy `indexed_canvas` and `canvas_lock` wherever the operation is the same: `size()`,
  `width()`, `height()`, `clear(c)`, `draw_point(x, y, c)` (clipped), `get_index(x, y)`, `row(y)`
  and `set_palette_color(i, color)`.
- It adds `pixels()` for the programs whose code indexes the screen as one array. `fired_cube`'s
  `i + 318`, `i + 640` taps and u_vga's 16-bit offsets depend on that.
- `set_palette_color` has two overloads, and the argument's type gives the scale (U11):
  - `set_palette_color(i, color)` takes 8 bits, as the canvas's does;
  - `set_palette_color(i, dac_color)` takes 6 bits. It keeps their low 6, as the VGA does, and
    scales them as the display scales them.
  - A bare `{r, g, b}` matches both, so it does not compile, and no call gets the other scale
    by accident.
  - `text_mode_canvas::set_dac_color(i, color)` becomes `set_palette_color`, with the same two
    overloads.
- `present(viewport)` stretches, or letterboxes for a 4:3 display as `retro_program::render`
  does today. That code assumes a viewport wider than 4:3 (§6).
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

- One setter covers every port: `set_palette_color(i, neutrino::color)` for 8 bits and
  `set_palette_color(i, dac_color)` for 6 bits (U11). `setrgb`, `set_dac`,
  `set_color(r, g, b)`, `set_color(0xRRGGBB)` and `text_mode_canvas::set_dac_color` go away.
- 0xRRGGBB tables become `neutrino::color` tables or `palette_builder` calls.
- The repeated ramps are written once each, where their bytes match: the fire gradient, the
  plasma's four-way mirror, the grey ramps, the `bas_logo` install, the 8-to-6-bit picture shift
  and `fade_palette_time`.
- Fades go to the engine's `fade_palette` where the pixels match. Bas's `u_pal` integer fades
  and oldskewlish's `IntLerp` fades stay where they don't, named by what they do.

### 3.4 Libraries by concept

```text
demos/demoscene/
  gallery/    effect_base, variants_effect, effects registry, gallery_scene, launcher, and the
              own effects' helpers (canvas_effect, keys, themes, pixels, tunnel_texture)
  screen/     screen, display presets, screen_effect, retrace_clock, palette helpers and fades
  raster/     lines, polygon fills (one edge walker), sprites and blits, blur and decay, scrolls
  geometry/   sine tables, 3D rotate/project/sort, meshes, retro_model
  text/       text_mode_canvas, ROM fonts and glyph access, glyph writers, retro_font
  runtime/    turbo_pascal (Real, random, clock, keys, retrace_task), glibc random, x86 conversion
  pictures/   picture and its decoding, Bas's GFXFX2 pictures (bas_pictures) and logo (bas_logo)
  assets/     the embedded files only: the HUD's font, the pictures, the models (U15)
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

### 3.9 One function per concept

Each row is the one function every demo calls for its concept. Names follow neutrino's, the
canvas's wherever the operation is the same (`draw_point`, `draw_rect_fill`, `set_palette`,
`fade_palette`), and are settled at their step's review. "Replaces" gives what the review found;
the class says whether a port's frames stay (§2.8).

**screen/:** the screen, its palette and its time.

| Concept | The one function | Replaces | Class |
|---|---|---|---|
| Screen memory and size | `screen`: `size()`, `width()`, `height()`, `centre()`, `row(y)`, `pixels()` | 6 buffer names; magic sizes and centres in about 40 ports | exact |
| One pixel | `draw_point(x, y, c)`, clipped; `get_index(x, y)` | the named plotters, and about 45 hand-written clip tests | exact |
| Boxes and spans | `clear(c)`, `draw_rect_fill(r, c)`, `draw_span(y, x0, x1, c)` | `cls`, `vga_fill`, row `memset`s, the fills' span loops | exact |
| The frame loop | `screen_effect` with `keys(in)` and `frame()`, over a display preset | 9 bases, 14 hand-written loops, about 20 `update()` overrides that read keys | exact |
| One palette entry | `set_palette_color(i, color)` for 8 bits; `set_palette_color(i, dac_color)` for 6 (U11) | `setrgb`, `set_dac` (twice, once unmasked), `set_color` (twice) | exact |
| Palette runs | `set_palette(first, span<const color>)` and `set_palette(first, span<const dac_color>)`; a 6-bit read-back, named at step 2 | 14 loops over 0xRRGGBB tables; 6-bit triple loops; `getpal`'s shadow copy | exact |
| A picture's palette | `dac_palette(const picture&)`: 8 bits to 6 by `>> 2` | 6 copies | exact |
| Integer ramps | `set_palette_ramp(first, count, dac_color from, dac_color to)`: entry first + k is from + (to − from)·k / count, unlike `palette_builder::ramp`, which rounds | 28 sites in 13 files; byte-exact on the 5 programs checked | exact |
| Bas's fades | `fade_step(a, b, k)` = a + (b − a)·k / 64, and `fade(from, to, k_first, k_last)` | `fadeup`, `fadedown`, `fademax`, `fadepal` | exact |
| oldskewlish's fades and time line | `int_lerp`, `fade_palette_lerp`, `fade_palette_time`, `timeline` | the IntLerp fade; the copies in `tunnel/bent_wormhole` and `plasma/palette_fade_plasma` | exact |
| Named ramps | `retro_gradient` (Gardhage's fire), `set_mirrored_ramps` (the plasmas), `make_shaded_palette` (RETRO's); grey ramps through `palette_builder::ramp` | 2, 4, 1 and 11 copies | exact |
| Copper lists | `show_copper_list(rows)`, `growing_band_colour(line)`, their tables in assets/ | 4 lists; `dithered_copper`'s two tables, which are `growing_bands_copper`'s | exact |
| Each family's time | `retro_deltatime(ft)`, `retro_counter`, `oldskewlish_milliseconds(ft)`, `oldskewlish_time_step(ft)`, `oldskewlish_seconds` | the bases' time code; 5 `+= deltatime·k`; 8 seconds taken from `time()` | exact |

**raster/:** pixels in bulk.

| Concept | The one function | Replaces | Class |
|---|---|---|---|
| Lines (U10) | `walk_line_pixels(a, b)` (RETRO's; `draw_line` and `draw_fire_line` on it), `wrapped_line_offsets(a, b)` (u_vga's), `zingl_line_pixels(a, b)` (oldskewlish's) | `walk_line`, `vga_line`, `trail_stars`' line | exact |
| Circles | `oldskewlish_circle_steps(r)` with `fill_mirrored_rows` and `plot_mirrored` | `draw_circle`, `add_circle`, `draw_circle_outline`, `jelly_ball`'s `plot4` and `fill4` | exact |
| Polygon fills | `quad_filler`: Marius Ellen's integer rule, three presets. `polygon_filler`: RETRO's float rule, its 11 fills become shades of one row loop. `check_map_256` | `bas_3d::polygon`, both `solid_fills`, `retro_poly`'s 11 fills, `check_map` (3 copies) | exact |
| Pictures onto the screen | `draw_picture(x, y, pic, picture_op)`, with `copy`, `keyed`, `or_keyed` and `add_saturated`, clipped to the screen's size; `copy_rect` | `displaypic`, `putsprite`, `putback`, `draw_image`, `draw_sprite`, `add_image`, and the copies in 6 ports | exact |
| Blurs | `mean_blur(screen, taps, decay, edges)` (RETRO's); `mean4_in_place(...)` (the fires' four-tap mean) | `blur_4`, `blur_8`; 3 loops in `taller_fire`, `fired_cube`'s `fadeout` and 3 more | exact |
| Passes over indices | `remap_indices(pixels, table)`, with `attenuate_table(num, den)` and `decay_table(...)` | `knot_splats`' 0.7 attenuate, which is `trail_stars`'; the own effects' 8 decay passes | exact / own |
| Map lookups | `gather(dst, offsets, source)` | `lut[map[i]]` in `bent_wormhole` and `index_wormhole` | exact |
| Scrolls | `scroll_left(row, by)`, `scroll_up(pixels, row_width)` | 13 row shifts, `retrace_scroller::shift_left` among them; 2 scroll-ups | exact |
| Stretches | `stretch_rows(...)` | STRSCR's differential sine, in one port and one own effect | exact / own |
| Fire | `flare_bottom`, `copy_rows` | 4 copies | exact |
| RETRO's pixel | `draw_point_wrapped`: clips rows only, so an x off the row lands in the next | `retro_gfx::put_pixel` | exact |

**geometry/:** tables, 3D and shapes.

| Concept | The one function | Replaces | Class |
|---|---|---|---|
| Sine tables | `fill_sine_table(table, sine_table_params)`: entry i is the rounding of amplitude · wave(double(2·turns·i)·π / size), plus the offset | about 35 tables in the ports and 10 in the own effects; `mode_q_plasma`'s `tables : table_plasma` | exact |
| u_3d tables | `u3d_sine_table()`, which is `lround(sin·128)`; `threedee_cos(i)` | 15 tables; ROT2's literal table equals the computed one in all 256 entries | exact |
| Bas's 3D | `u3d_rotate(p, angles, tables)`: integer yzx, `/ 128` at each stage. `u3d_rotate_real`, `u3d_project(p, dist, centre)`, `u3d_faces_front` | 6 inline rotations (3 of them at negated angles), 9 projections, `bas_3d`'s | exact |
| Depth order | `hoare_sort(first, last, less)`; `sort_faces(faces, depth)` by mean depth | 8 mean-depth quicksorts, `bas_3d::quicksort`, `retro_model::quicksort` | exact |
| RETRO's 3D | `retro_model` on euler types; `retro_angles::advance(deltatime)`; `rotate_vertex`, `project_vertex`; `retro_cosine` on `euler::dot` | the boilerplate of 11 RETRO cubes and `tumbling_stars`; 4 vertex turns written inline | exact |
| Meshes | `meshes.hh`: Bas's cube, deca, hexagon, L4A and TMAP cube as `quad_mesh`; the own effects' `triangle_mesh` cube, octahedron, icosahedron and hex ring | 12 copies in the ports; the 3 meshes `environcube` copies from `trans_glass3d` | exact / own |
| 3D in the own effects | `spin` (an orientation, its angular velocity, its keys); `perspective` over `euler::projective3`; `back_to_front(depths)`; `face_normal`, `faces_viewer`; `depth_shade` | 13 spin blocks; about 23 projections; 5 painter's sorts; 3 normal and cull pairs; 5 depth-to-index maps | own |
| Surfaces in the own effects | `for_each_sphere_normal`, `blinn_phong`, `height_map`, `floor_uv`, `orbit(t, centre, amplitude, rate, phase)`, `ring_index` | 5 sphere and normal maps; 3 height maps; 2 floors; 9 Lissajous centres; 5 ring patterns | own |

The sine-table builder covers every port that writes its angle as `2kπ·i / n`, in whatever
order. Four tables keep their own loops, because their angles are other doubles:
`metaballs/lit_metaballs` (`i / 180·π`), `plasma/cycled_plasma` (a `float` π),
`spiral_twister/spiral_scroller` (a stepped angle) and `lissajous/dot_chain` (Turbo Pascal's
Real).

**text/:** glyphs and scrollers.

| Concept | The one function | Replaces | Class |
|---|---|---|---|
| A glyph's pixel | `rom_glyphs::of(mode)`; `rom_glyphs::lit(c, row, column)` | the bit test in 20 files; 20 copies of the ROM font made per effect | exact |
| Text on the screen | `for_each_text_pixel(glyphs, text, origin, f)` | Bas's `writetxt` (in `dot_figures`, `dithered_copper` and `xfade`), `credits_roll`'s, `retro_font::put_string` | exact |
| Scroll text | `scroll_text` (it wraps, or stops one short); `glyph_cursor::advance`; `feed_column`, `feed_cells` | 6 text cursors and `next_char`; 9 column cursors; 7 edge feeds | exact |
| Text screens | `set_split_band`, `define_row_glyphs`, `centred`, `bios_dac_color` | 9 setups | exact |
| RETRO's font | the 8x8 ROM rows: RETRO's table is IBM's, bit-reversed, with 93 of its 96 glyphs equal | `retro_font`'s table | exact for `mask_effect`, which draws none of `!`, `"` and DEL |
| Text in the own effects | the canvas's `draw_text` | 5 writers built from `text_mask` and `draw_point` | own |

**runtime/, assets/:**

| Concept | The one function | Replaces | Class |
|---|---|---|---|
| Turbo Pascal | `software_real`, `turbo_pascal::random_generator`, the clock, `key_buffer`, `delay`, `wait_retrace`, `page` and `flip` | `bas_program`'s; 5 second-page copies | exact |
| C runtimes | `glibc_random`; `oldskewlish_int_random`, `oldskewlish_float_random` | `retro_random`; oldskewlish's | exact |
| x86 results | `x86_int`, `x86_sum`, `x86_unsigned(double)`, `x86_clamp` (on `euler::clamp`), `float_to_fp16`, `fixed16` | 3 casts through `long long`; 6 clamps and 2 `CLAMP256`s; 5 16.16 sites | exact |
| Pictures | one `picture` (indices and a palette); `decode_picture` through onyx_image (§3.6) | `indexed_picture`, `retro_image`, `oldskewlish_gfx::image`, `bas_logo`'s data, 9 offscreen buffers in the own effects | exact / own |
| Bas's logo | `bas_logo::install_palette`, `bas_logo::put` | 5 installs (every one in the gallery) and 2 puts | exact |

**gallery/:** the own effects' helpers.

| Concept | The one function | Replaces | Class |
|---|---|---|---|
| The base (U12) | `canvas_effect`: the canvas, `present`, `seconds(dt)`, `time()` | the same members and `render()` in all 46 | own |
| Keys | `held_axis(in, minus, plus)`, `held_arrows(in)`, `cycle(value, count)`; clamps by `euler::clamp`; R calls `reset()` | 16 held adjusts, 5 steerings, the mode cycles, 4 R handlers that copy `reset()` | own |
| Themes | `palette_theme` tables built with `palette_builder` (a gradient through stops, U13), `power_ramp`, `sine_rainbow`, `cycle_theme` | a theme `switch` in nearly every own effect; the "Solar" ramp 11 times, 3 of them byte-identical | own |
| Per-pixel loops | `shade_pixels(lock, f(x, y))`, `fill_rows(lock, y0, y1, f(y))`, `checker(x, y, cell)`, `hash2`, `stamp` | 7 shader loops, 8 row gradients, 7 checker tests, 2 hashes, 8 splats | own |
| Drawing | the canvas's `draw_circle_fill`, `fill_polygon`, `draw_triangle_fill` and `draw_line`; euler's iterators where the effect works per pixel (§3.10) | 7 discs, 5 triangle fills and 2 blended lines written by hand | own |

**Alike, but kept apart.** Merging these would change a port's frames:

- Bas's `u_pal` fades and oldskewlish's IntLerp fade round differently.
- `trail_stars`' blur, `(sum >> 2) − 1` with rows that wrap, is not RETRO's mean blur.
- `hoare_sort` cannot become `std::sort`, which orders equal depths differently.
- The three port line rules stay three (§3.8).
- `raycast_tunnel` wraps the whole 16-bit texel offset, so u carries into v. Its lookup is
  `texture256::at_offset(o)`; the own effects' per-axis wrap is `at(u, v)`.
- `mask_effect`'s angle update adds a double to a float vector, which rounds the double first.
- `chaos_zoom` adds the centre before it rotates.
- The dweets' idioms (U7), the metaball fields and the wormhole map generators keep their
  programs' arithmetic.

### 3.10 Every use for euler

The review found 465 places where euler's types or functions could replace demo code. 98 are
exact and 36 need a hash check; 263 are in the gallery's own effects, and 64 would change a
port's frames. The counts below are of files.

| euler | Ports, exact | Ports, hash check | Own | Cannot, and why |
|---|---|---|---|---|
| Types as storage: `vec2`, `vec3`, `point2`, `point3`, `matrix<float, 3, 3>`, `radian` | 36: the 3D and star structs, RETRO's vertex and matrix, `color3`, `bas_3d`'s points, the metaball and particle structs | 12, where arithmetic moves with them: particle steps, Gardhage's fire gradient by `point2::lerp` | 39 | 7: `dot_matrix_scroll`, `mask_effect`'s angles, `chaos_zoom`, 3 dweets |
| Rotations: products of `rotation_matrix3_x/y/z`, `matrix * vector`, `quaternion` and `to_matrix3` | `raycast_tunnel`'s matrix storage | RETRO's `rotate` (Rz·Ry·Rx, the same products term for term), `raycast_tunnel`'s camera (Ry·Rx·Rz), `tumbling_stars`, 3 dweets | 6 hoisted matrices go back to `matrix * vector`; the 13 spin blocks | Bas's integer turns; `checkerboards`' rows; `glowing_torus`, whose 0.7·sin is no rotation; `rotating_starfield`; one dweet |
| Projection: `projective3`, through the shared `perspective` | — | — | 12 | the integer projections, RETRO's, `trail_stars`', one dweet |
| `dot`, `cross`, `length`, `normalize`, `distance` | `retro_model`'s `length` and lighting; the back-face tests | `lit_metaballs`, `threshold_metaballs`, 2 dweets | 14 | `exploding_particles`, `hidden_lines`, one dweet: int16 wraps or another order |
| `clamp`, `saturate`, `min`, `max` | 8: `x86_clamp`, `CLAMP256`, `retro_color`, `mandelbrot`, `scale` | — | 35 | `oldskewlish_gfx`, `retro_gfx`: they truncate before they clamp |
| `mix`, `lerp`, `smoothstep`, `step` | — | — | 13 | 7: `mix` is a(1 − t) + bt, and the ports' a + t(b − a), IntLerp and `floor`'s integer lerp round otherwise |
| `fract`, `mod`, `fmod` | 4 | — | 10 | 4: euler's `mod` is floored where Pascal's truncates; `fmod` throws on 0 when `EULER_DEBUG` is set, so the dweets' `M` stays |
| Angles: `radian`, `degree`, `to_radians`, `two_pi`, `half_pi` | 13: euler's constants equal the ports' 2π and π/2 bit for bit | 3: `a·π / 180` against euler's `a·(π / 180)` | 18 | `bas_3d.hh` |
| `sin`, `cos`, `sincos`, `atan2` | 7, every dweet's `S`, `C` and `T` among them: euler's scalar forms call `std::` | — | 3 | the Turbo Pascal sines of `mode_q_plasma` and `palette_fade_plasma` |
| `complex`, `polar` | — | 7: `mandelbrot`, 3 dweets, `twist_scroller`, `bent_wormhole`; `julia_zoom` stays x87 (§3.7) | 4 | — |
| The DDA iterators | — | — | 5: `waving_flag`'s disc and ellipse, `field_lines`' disc, `glenz_vector`'s line, `vectorballs`, `water_reflection` | the ports' rules (§3.8), 6 files |
| `random_vec`, `random_angle` | — | — | 4, if U13 allows | the programs' own sequences (glibc's, Turbo Pascal's) |

euler lacks three things the demos need (U14), and has one trap:

- **Scalar `lerp` and `smoothstep`.** Both take only vectors. For scalars euler has only `mix`.
- **One `lerp` formula.** `point2` and `point3` interpolate as a + t(b − a), vectors as
  (1 − t)a + tb.
- **Compound assignment on vectors and points.** There is no `+=`, `-=`, `*=` or `/=`, although
  quaternions and angles have them. The ports' steps read `p = p + d`.
- **The trap: 3x3 rotations.** `rotation_matrix3_x/y/z` return 4x4 matrices, so 3D code without
  translation takes `submatrix<3, 3>` or works in `vec4`. This one needs no change; it is noted
  so that step 4 does not mistake it for a 3x3 matrix.

The engine has three gaps (U13):

- euler's random helpers call `g.uniform(min, max)`, while `neutrino::random_generator` has
  `between(min, max)`.
- `palette_builder::ramp` runs between two entries; there is no gradient through several stops,
  and 16 or more theme palettes build one by hand.
- `text_mode_canvas`'s `rom_font` rebuilds the BIOS rows by rendering each glyph through
  `text_mask`, although onyx_font holds the rows and a CP437 table.

The user chose the shapes of the two the engine gets (2026-12-29), each as recommended:

- **Stops at entries.** `b.ramp({{1, navy}, {153, cyan}, {255, white}})` takes `palette_stop`s,
  each an entry and its colour, and runs a `ramp()` from each stop to the next. Entries are the
  unit of every other `palette_builder` call, and a jump in colour is two stops on neighbouring
  entries.
- **The ROM table, from onyx_font.** onyx_font exposes the three tables its BIOS fonts are made
  from, and `bios_font_rows(bios_font)` returns one as a span: row y of glyph c at
  `c * rows + y`, bit 7 leftmost, as int 10h function 1130h gives it. It needs no application.
  `rom_font` goes in step 4, and the ports index the span.

## 4. Decisions for the user

| # | Question | Options | Recommendation (U1–U5, U9, U10, U12–U14: decided as recommended; U11: the user's own choice) |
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
| U11 | `set_dac_color` means 6 bits on the screen and 8 bits on `text_mode_canvas` (§3.1) | (a) `text_mode_canvas`'s 8-bit setter becomes `set_palette_color(i, color)`, and a 6-bit `dac_color` goes to `set_dac_color`; (b) one name overloaded on the type: `set_palette_color(i, color)` and `set_palette_color(i, dac_color)`. A check of the value inside cannot tell the scales apart, since 0–63 is valid in both; an overload on three plain ints would let one pair of braces change the scale | **Decided: (b)**, the user's choice. The type gives the scale, and a bare `{r, g, b}` does not compile |
| U12 | The boilerplate of the 46 own effects | (a) a `canvas_effect` base in `gallery/` that owns the canvas, the time and `present()`; (b) free helpers, and each effect keeps its members | **(a)**: all 46 repeat the same members and `render()`, and the base mirrors `screen_effect` for the ports |
| U13 | The engine's gaps (§3.10) | (a) all three: a `palette_builder` gradient through stops, the BIOS rows by CP437 byte from onyx_font, and euler's `uniform(min, max)` on `random_generator`; (b) the first two, and the own effects keep `between`; (c) none: helpers in the demos | **(b)**: the gradient and the font rows are general and each removes hand-built copies; `uniform` would be a second name for `between`, for 4 one-line sites |
| U14 | euler's gaps (§3.10) | (a) add scalar `lerp` and `smoothstep` and compound assignment on vectors and points, upstream with tests, and document the two `lerp` formulas; (b) as (a), and make the two formulas one; (c) none: the demos use `std::lerp` and `p = p + d` | **(a)**: additions change no result; one formula would change the numbers of code that uses euler today |
| U15 | What `assets/` holds (the user, 2026-12-30: "it should be solely embedded resources there") | — | The embedded files only. The code that decodes or generates data lives in a library directory: `pictures/`, `gallery/tunnel_texture`, the copper card's `copper_ramps`. The models that were raw strings in `retro_assets` are their original OBJ files, embedded |

## 5. Steps

Every step ends with the debug demoscene suite passing and every port hash unchanged.
Mutation runs then break each newly shared function and check that its users' hashes fail. The
release suite runs when a step touches optimised arithmetic, such as the SSE2 decay or the float
time helpers. There is one commit per step. The tests' probe classes follow the API; the hashes
do not change.

0. **Upstream first.** euler's additions (U14) go into euler with their tests, built in GCC
   Debug and clang-18 Release, and are pushed. The engine's (U13) go into neutrino with theirs,
   each in its own commit.

   Done 2026-12-29:
   - euler 13125a0: scalar `lerp` and `smoothstep`; `+=`, `-=`, `*=` and `/=` on matrices and
     vectors wherever `a = a op b` is defined, and on points; both `lerp` formulas documented.
   - onyx_font 1d32bfd: the BIOS fonts' ROM tables.
   - neutrino 40678d44: `palette_builder::ramp` through stops. 86b28e98: `bios_font_rows`.
   - Asked for by the user during the step: failsafe 438cc7d makes every `ENFORCE` message
     lazy, its arguments evaluated only when the check fails, and removes the chained
     `ENFORCE(cond)("message")` form; neutrino-cmake a7240ed pins it.
   - Every test passes, neutrino's and the gallery's, with the gallery's assertions as before.
1. **Screen and base.**
   - Add `screen`, the display presets and `screen_effect`.
   - Rename `text_mode_canvas::set_dac_color` to `set_palette_color`, and give it the
     `dac_color` overload (U11).
   - Move the children of `mode13h_program` (10), `retro_program` (27), `oldskewlish_program`
     (14) and `table_plasma` (3), the 9 scrollers, the 3 text-mode coppers and the 8
     hand-written loops onto it.
   - Rebase the Turbo Pascal and dweet layers on it.
   - Delete the old bases. About 80 files, mostly mechanical.

   Decided by the user at the step's start (2026-12-29), each as recommended:
   - **The base over the two screens** is a template, `basic_screen_effect<Screen>`, with the
     aliases `screen_effect` (over `screen`) and `text_screen_effect` (over `text_mode_canvas`),
     as the engine's `canvas<K>` has `indexed_canvas`. The frame loop is written once.
   - **Presets are named `display` values**: `mode_13h`, `retro_320x240`, `mode_q`,
     `oldskewlish_x86`, `oldskewlish_x`, `vga_640x480` and the plasma's `unchained_80x400`.
     Whether a frame starts clear or keeps the last one is the program's:
     `screen_effect(mode_13h, frame_start::keep)`.
   - **The families' runtime goes to its final home now**: `glibc_random` in `runtime/`, the
     oldskewlish random helpers beside it, and the families' time helpers in `screen/`, so step 4
     does not rename them again.

   Done 2026-12-29:
   - `screen/`: `display.hh` (the mode 13h sizes, `dac_color`, the presets), `screen`,
     `screen_effect` with its two aliases, `frame_time` with RETRO's `retro_deltatime` and
     oldskewlish's `oldskewlish_milliseconds` and `oldskewlish_time_step`, and
     `retrace_clock`, moved there. The root `screen.hh` is gone.
   - `runtime/glibc_random.hh`: `retro_random` renamed `glibc_random`, keeping only `rand()`;
     RETRO's `retro_unit` and `retro_below` and oldskewlish's `oldskewlish_int_random` and
     `oldskewlish_float_random` are free functions beside it.
   - `oldskewlish_gfx::to_color`: SetColorPalette's 0xRRGGBB to a colour. Step 2 turns the
     tables into colours.
   - All of these ports are moved: `mode13h_program`'s 10, `retro_program`'s 27,
     `oldskewlish_program`'s 14, the table plasmas' 3 (on `unchained_80x400`, `table_plasma`
     now only their sine tables), the 9 scrollers and the 3 text coppers (on
     `text_screen_effect`), the 5 indexed hand-written loops (`mode_q`, `vga_640x480`,
     `mode_13h`), `bas_program` and `dwitter_program`. The base reads keys before the frames,
     so the 3 loops that read Enter after theirs now restart in the same update. No test
     presses Enter on them, and no hash changes.
   - The scrollers' base is gone: `shift_left` and `next_char` are free functions in
     `effects/text_mode/text_scrolling`, each scroller keeping its own place in its text and
     restarting on R in its `keys()`. `shift_left` now throws for row 204, which is only
     partly in video memory (the old one read past it), and for a cell count outside 0 to 80.
   - The old bases and `retrace_scroller` are deleted, with their tests. Their checks moved to
     `tests/lib/test_screen.cc`, `test_screen_effect.cc` and `test_text_scrolling.cc`, together
     with the new ones: every preset's start, both DAC scales, the unchained scan-out, a display
     that runs out of rows, the 4:3 fit, keys before frames, `new_screen`, the families' clocks,
     and that a bare `{r, g, b}` does not compile (planned for step 2, done here).
   - The step's review found no frame changed. Fixed from it: a moved-from `screen` is 0x0 and
     `present()` on it throws; `create()` refuses a display that would divide by zero, one whose
     maximum scan line `set_max_scan_line` would refuse, and one with no retraces;
     `oldskewlish_x86` scans out as `mode_13h` does (400 scanlines, maximum scan line 1), since
     it is mode 13h; `shift_left` no longer copies a row onto itself for 0 cells; `screen` has
     the canvas's `point` overloads of `draw_point` and `get_index`; two missing includes.
     `screen::row` stays checked, throwing `std::out_of_range`, where the canvas lock's is not.
2. **Palettes.**
   - Reduce to `set_palette_color` with its two overloads (U11), and `set_palette` with its two.
     A test checks that a bare `{r, g, b}` does not compile (written in step 1).
   - The RETRO ports that scale 6-bit values by hand (`(c & 63) << 2` in `mask_effect` and
     `phongcube`, `v * 4` in `firecube`, `sine_curve` and others) pass a `dac_color`, which
     `retro_320x240`'s shifted scale shows the same way.

   Decided by the user at the step's start (2026-12-29), as recommended: **the 6-bit read-back**
   is a free `to_dac_color(const color&)` beside `dac_color`, the inverse of `from_vga6`: the
   colour's top 6 bits, which on both scales is what a `dac_color` set. The screens keep the
   canvas's one getter, `get_palette_color`; Bas's shadow copy of the DAC goes.

   Decided by the user the same day, as recommended: **no integer ramp helper.** §3.9's
   `set_palette_ramp(first, count, from, to)` fits 2 of the ports' 17 integer palette loops
   cleanly: most step their channels by different divisors (`30 + i/6`, `20 + i/7`) or count
   from entry 1, and some ends would be 64 or −1, which a `dac_color` cannot hold. Each loop
   stays one line of its program's formula, through `set_palette_color(i, dac_color(...))`, or
   through `setrgb` in the Bas ports until step 3 renames it.
   - Turn 0xRRGGBB tables into colours.
   - Write the shared ramps and fades once each: the `screen/` rows of §3.9.

   Done 2026-12-29:
   - `screen/display.hh`: `to_dac_color` and `dac_palette`, a picture's 256 colours as DAC
     entries. `screen` gained `set_palette(first, colors)` for 8 and 6 bits and
     `set_palette(palette)`, the canvas's.
   - `screen/palette`: `set_mirrored_ramps` (the 4 plasmas, `checker_plasma` included),
     `retro_gradient` (Gardhage's fire, both copies; it works out k / count first, which the
     other order of the floats does not match in 261 entries of the ends 0 to 63) and
     `grey_palette` (`scrollercube`, `trail_stars`, `dwitter`, `bent_wormhole`'s map; the
     framework's `linear_gradient(0, 0, 255, 0xffffff)` is exactly these greys).
   - Bas: `pal_type` is 256 `dac_color`s; `getpal` reads the screen back, so the shadow DAC
     is gone; the four fades are one `fade` loop over `fade_step`; `setvideo` installs
     `vga_palette()`. `bas_logo::palette()` is 256 DAC entries, so its 5 installs are one
     `setpal` or `set_palette` each (no `install_palette` was needed). The 5 picture shifts are
     `dac_palette`.
   - oldskewlish: the gradients and `fade_palette` return colours, and the 12 `to_color` loops
     are palette runs; `int_lerp` is IntLerp, used by the fades and `quadratic_sprite`;
     `timeline` and `fade_palette_time` replace the two copies in `palette_fade_plasma` and
     `bent_wormhole`. `tunnel_texture::palette` and `floor_effect`'s texture palette are colours.
   - The RETRO ports that wrote `v * 4` or `(c & 63) << 2` pass a `dac_color`: v·4 mod 256 is
     (v mod 64)·4 for every integer, so the shifted scale shows the same bytes. The text
     coppers pass `dac_color`, every value of theirs at most 63.
   - Not done here: `make_shaded_palette` has one copy, so nothing to share, and the two float
     green ramps (`flatcube`, `flatshadedcube`) stay loops like the integer ones;
     `dithered_copper`'s byte table into `setrgb` belongs with the copper lists of step 4.
   - Tests: `tests/lib/test_palette.cc`, and new cases in `test_screen`, `test_bas_program`,
     `test_bas_logo` and `test_oldskewlish_gfx`; 210 cases, every port's hashes unchanged. The
     review found no frame changed; fixed from it: two orphaned comments, `retro_gradient`'s
     formula as written, unused includes, a mirror test that could not fail, the run setters'
     documented range, and `timeline::progress` throwing for a span of 0 rather than giving NaN.
3. **The Turbo Pascal layer.**
   - Give the Bas API neutrino names and turn `sprite_rec` into `sprite`.
   - Move the runtime to `runtime/`.
   - Make 1-based arrays and loops 0-based where the index is not part of the arithmetic, and
     rename the Pascal-style locals. 24 ports plus the layer.
   - Decided by the user after step 2 (2026-12-29): the naming pass also renames
     `oldskewlish_gfx::fade_palette`, the IntLerp fade, to §3.9's `fade_palette_lerp`, since the
     canvas's `fade_palette` does another thing.

   Decided by the user at the step's start (2026-12-29), all as recommended:
   - **The names:** `setvideo` → `set_mode_13h`, `displaypic` → `draw_image`, `vretrace` →
     `wait_retrace`, `cls` → `clear`, `putsprite` → `draw_sprite`, `putback` → `erase_sprite`,
     `movesprabs` → `sprite::move_to`, `vga_fill` → `draw_rect_fill`, `scalepic` →
     `draw_image_scaled`, `flip` stays; `setpal`, `getpal`, `clearpal`, `cyclepal` →
     `set_palette`, `get_palette`, `clear_palette`, `cycle_palette`; `fadeup`, `fadedown`,
     `fademax`, `fadepal` → `fade_in`, `fade_out`, `fade_to_white`, `fade_to`; `keypressed`,
     `clearkeybuf`, `waitkey` → `key_pressed`, `clear_keys`, `wait_key`; `pal_type` →
     `palette`. `setrgb` goes: the ports call `set_palette_color` with a `dac_color`.
     `randomize`, `random` and `delay` keep Turbo Pascal's names.
   - **The sprite:** `sprite_rec` → `sprite` with `last_x`, `last_y`, `x`, `y`, `width`,
     `height`, `pixels`, `color_key` (an `int`, -1 for none, as Bas wrote it) and `or_into`.
   - **The runtime:** `retrace_task.hh` and `turbo_pascal_real` move to `runtime/`, and a new
     `runtime/turbo_pascal` holds `turbo_pascal_random` (System's RandSeed and Random, and
     Randomize's seed from a time of day; `turbo_pascal::random_generator` since, below) and
     DOS's time of day counted from retraces.
     `bas_program` keeps the waits that are coroutines (`wait_retrace`, `delay`, `wait_key`).

   Done 2026-12-29:
   - `bas_program` has the names above, each documented with the routine of Bas's unit it is
     (`u_vga's putsprite`, `System's Random`); `sprite` carries `move_to`. Its random numbers
     are a `turbo_pascal::random_generator`, and `randomize` takes
     `randomize_seed(time_of_day_after(now))`.
   - `runtime/`: `retrace_task.hh`, `turbo_pascal_real` and the new `turbo_pascal`
     (`random_generator`, `time_of_day`, `time_of_day_after`, `randomize_seed`), all in
     `turbo_pascal`, as the Real arithmetic is: decided by the user after the step's commit
     (2026-12-29), the generator named as neutrino's `random_generator`.
   - The 24 ports: Bas's locals named for what they hold (`nofsprites` → `sprite_count`,
     `idxarr1` → `phase_a`, `virscr` → `page`, `bckscr` → `background`, `stab` → `sine`,
     `sctr` → `phase`, `xp`/`yp` → `drawn_x`/`drawn_y`, `writetxt` → `write_text`, ...), loops
     written `i < n` for `i <= n - 1`, and the sprites', rings', stars' and two scrollers'
     arrays 0-based. Where Bas's number enters the arithmetic it stays his: the sprites'
     phases from their number counted from 1, the text writers' first column 8 pixels in,
     `hue_scroll`'s, `dycp`'s and `dot_matrix_scroll`'s positions, which colour the text,
     `logo_zoom`'s 1..n blocks and the logo puts that read from column 1. The register names
     of `checker_plasma`'s assembler stay. Three sine tables that kept an entry no index
     reached lost it; `dot_figures`' table is Bas's data and keeps its 1001 entries.
   - `oldskewlish_gfx::fade_palette` is `fade_palette_lerp`.
   - The cards' formula lines keep Bas's names (`diffsin`, `ColTab`, `stab`): they describe his
     programs, not this code.
   - Tests: `tests/lib/test_turbo_pascal.cc`, `test_bas_program` in the new names, and a
     GRAPHSCR frame past its text's end, where the 0-based scroll position starts again (the
     old 1-based loop drew the same frame); 213 cases, every port's hashes unchanged. The
     review compared all 24 ports line by line with the code before and found no frame
     changed, nor the order of the random numbers; fixed from it: an unused `seed()`, a
     formula line the rename had reached, a comment's column.
4. **Libraries by concept.**
   - Create the directories.
   - Add the `raster/`, `geometry/`, `text/`, `runtime/` and `assets/` rows of §3.9, merge the
     identical copies into them, and name the remaining variants by their rule.
   - Point the ports at the shared functions. About 60 port files.
   - Load every picture through `load_image` into one picture type (§3.6). The CEL codec, if
     U9 (a), lands in onyx_image first, tested and pushed there.
   - Move the ports to euler (§3.10): first the exact rows, then the hash rows one at a time,
     each kept only if its hashes stay.

   Decided by the user at the step's start (2026-12-29):
   - **Six sub-steps, a commit each**, with its review, tests and mutations: 4a moves the files
     that are one concept into their directories, and nothing else; 4b `text/`; 4c
     `geometry/`; 4d `raster/` and the copper lists; 4e the pictures, the CEL codec in
     onyx_image first; 4f euler, the exact rows and then the hash rows. The files that mix
     concepts (`bas_3d`, `oldskewlish_gfx`) are split by the sub-steps their parts belong to.
   - **§3.9's names are decided as written.** Where a sub-step would name a function otherwise,
     it asks first.

   4a, done 2026-12-29: the files that are one concept moved, their code unchanged and every
   include rewritten. `gallery/`: the registry (`effects`), `gallery_scene`, `launcher`,
   `effect_base` and `variants_effect`. `text/`: `text_mode_canvas`, `retro_font`.
   `raster/`: `retro_gfx`, `retro_poly`. `geometry/`: `retro_model`. `assets/`, beside the
   files: `bas_pictures`, `retro_image`, `bas_logo`, `tunnel_texture`, `retro_assets` (moved
   out again by U15).
   `runtime/`: `x86_conversion`, and `bas_program`, the Turbo Pascal layer, with its runtime.
   `screen/`: `retro_color`, RETRO's palette builder. `bas_3d` and `oldskewlish_gfx` stay at
   the root until their parts move. 213 cases, every hash unchanged.

   From here the user asked for the rest of the plan to be done without asking (2026-12-29):
   each sub-step's choices are mine, recorded with it.

   4b, done 2026-12-29: `text/`.
   - `rom_glyphs` (`of(bios_font)`, `height`, `glyph`, `row`, `lit`) views the engine's ROM
     tables, so the 20 ports that built their own copy through `rom_font` and tested its bits
     by hand index one table; a column outside the glyph is unlit, as a shifted byte reads it.
     `rom_font` is gone, and `text_mode_canvas` loads its glyphs from `rom_glyphs`.
   - `for_each_text_pixel(glyphs, text, origin, f)` is Bas's `writetxt` (`dot_figures`,
     `dithered_copper`, `xfade`, `dycp`'s character), the scaled writers of `twist_scroller`
     and `firelogo`, and RETRO's `RETRO_PutString`: `retro_font`'s table is IBM's 8x8 font
     bit-reversed but for `!`, `"` and DEL, which `mask_effect`'s help does not use, so it is
     gone. `credits_roll` draws one row of its glyphs a retrace, so it tests `lit` itself,
     its row on a `glyph_cursor`. `centred(width, size)` is the three centrings.
   - `scroll_text` (it wraps, or with `last_character::hidden` starts again one short) is the
     15 text cursors and `next_char`; `chartest_scroller` now holds CHARTEST's whole text,
     hidden last character and all, where it had cut that character off; where Bas's 1-based
     index enters the arithmetic (`hue_scroll`, `dot_matrix_scroll`) it is `position() + 1`.
     `glyph_cursor(columns, repeat)` is the column cursors of 6 text-mode scrollers and the row
     cursors of the two spirals; each takes the next character when `advance()` passes the
     glyph's end, where the programs took it at the next frame's start, and nothing reads it
     in between.
     `amiga_spiral_scroller` keeps Pascal's length byte as its first character, and
     `band_scroller` its own bit count, whose first column is bit 8, past the byte.
   - `feed_column` (mode 13h) and `feed_cells` (text mode) put the glyph's column at the
     screen's edge: `pixel_scroll`, `hue_scroll` and 5 text-mode scrollers. `word_scroll`'s
     doubled lines, the spirals' bitmaps and the sine scrollers' dot tables keep their loops
     over `lit` and `row`.
   - `text_mode_canvas`: `bios_dac_color(i)` (the canvas's start and `thedraw_scroller`'s
     restore), `set_split_band` (`smooth_scroller`, `band_scroller`) and `define_row_glyphs`
     (`glyph_sine_scroller`, `bump_scroller`).
   - `shift_left` stays in `effects/text_mode/text_scrolling` for 4d's `scroll_left`.
   - Tests: `tests/lib/test_rom_glyphs.cc`, `test_scroll_text.cc`, new cases in
     `test_text_mode_canvas`; `test_retro_font` and `next_char`'s case are gone. 221 cases,
     every port's hashes unchanged. The review compared each port with the code before and
     found no frame changed; fixed from it: a shadowed local, stale includes, comments that
     said the text screen needs the application for its fonts (it needs it for its canvas),
     and the two feeds now check the whole glyph's place before they write. Mutations of the
     library (18) were all caught.

   4c, done 2026-12-29: `geometry/`.
   - `u3d.hh`: `u3d_rotate(p, angles, tables)` is u_3d's `rotate` and the five copies of it
     that 3DCUBE, 3DCUBESH, 3DHOLESH, 3DHEXASH and 3DL4A carry; `u3d_rotate_real` is
     `rrotate`; `u3d_project(p, distance, centre)` is `conv3dto2d`, and the copies' own
     `(-x·d) / (z - d)` is the centre less it, since integer division truncates;
     `u3d_faces_front` is `!checkfront`. Their tables: `u3d_unit_tables()` (u_3d's, both
     negated), `threedee_tables()` (THREEDEE's: the sine, the cosine negated; 3DCUBE, 3DL4A
     and 3DHEXASH) and `wrapped_cos_tables()` (3DCUBESH, 3DHOLESH).
   - The plan's `threedee_cos(i)` was named for the wrong unit: THREEDEE's cosine is its
     `ctab`, `round(-cos·128)`, and the read `stab[(i + 192) mod 255]` is 3DCUBESH's,
     3DHOLESH's, BOPS's, CUBE's and the ROT programs'. It is `wrapped_cos(sine, i)`, over any
     256-entry sine table, so the ROTs can use it in step 5.
   - `depth_sort.hh`: `hoare_sort(first, last, less)` is u_3d's quicksort and RETRO's, its
     ties where theirs fall; `sort_faces(faces, z)` with `face_depth{depth, face}` is the 8
     mean-depth sorts. `bas_3d` keeps only u_vga's `polygon` and `vga_line`, for 4d.
   - `meshes.hh`: `bas_cube` (3DCUBE, 3DCUBESH, 3D_13H; its faces also 3D_FCUBE's and 3D_13H's
     bar and triangle), `bas_hexagon` (3DHEXASH's points, 3DHOLESH, 3D_13H's deca), `bas_l4a`
     and `bas_tmap_cube` (3D_TMAP1, 3D_TMAP3, as a `triangle_mesh`). 3D_LINE's cube and deca,
     3D_FCUBE's smaller cube and 3DHEXASH's ten faces are their programs' own and stay there.
   - `sine_table.hh`: `fill_sine_table(table, sine_table_params)` over any random-access range
     of integers or reals, with `period` apart from the table's size (most of Bas's tables
     span 255 entries of 256), `turns`, `shape` (`wave::sine` or `cosine`) and `rounding`
     (`nearest`, or `toward_zero` for `palette_fade_plasma`). 25 tables in 18 ports and u_3d's
     own were checked bit for bit against their loops under GCC and clang before they went.
     Kept: `bob_snake` (its bias inside the truncation), the float-π tables
     (`strscr_stretcher`, `multi_sprites`, `cycled_plasma`), `lit_metaballs`, `dot_chain`,
     `spiral_scroller`, `mode_q_plasma`'s software sine, and `twist_scroller`'s functions.
   - RETRO: `retro_angles::advance(deltatime, rate)` is the ten cubes', `tumbling_stars`' and
     `mask_effect`'s angle bookkeeping, and `retro_model::rotate` takes it; `retro_turn`,
     `rotate_vertex` and `project_vertex` are RETRO_RotateVertex and RETRO_ProjectVertex,
     written out in `tumbling_stars` and `glowing_torus`, whose stars are now model vertices.
     Moving `retro_model` onto euler's types is 4f's.
   - Tests: `tests/lib/test_u3d.cc`, `test_depth_sort.cc` and `test_sine_table.cc`, three new
     cases in `test_retro_model`; `test_bas_3d` keeps u_vga's two. 237 cases, every port's
     hashes unchanged. The review compared every inline copy with the new functions over every
     mesh point for 524k angle triples, and both old quicksorts with `hoare_sort` over 738k
     arrays full of ties, and found no frame changed; fixed from it: two attributions
     (3D_TMAP1's cube is Jeroen Bouwens's, and 3D_TMAP3's too), the model's doc that the new
     structs had parted from its class, three stale includes and a missing `<algorithm>`, and
     a test name that promised halves the u_3d tables never hold. Of 26 mutations three
     survived, and three sharper tests catch them: the angles add in double (a start where
     float ends a step away), the turn takes the float sines (an angle where glibc's float and
     double differ), and the sort draws the far faces first, which no convex, culled cube
     shows.

   4d, done 2026-12-29: `raster/` and the copper lists.
   - Lines (U10): `raster/lines.hh` holds three iterators on euler's `dda_iterator_base`, each
     ending at euler's `dda_sentinel`: `walk_line_pixels(a, b, width, height)` is RETRO's walk,
     which skips the steps off the screen, and `draw_line` and `draw_fire_line` loop over it;
     `wrapped_line_offsets(a, b)` is u_vga's `vga_line`, its 16-bit offsets wrapping at 64 KiB
     (`hidden_lines`); `zingl_line_pixels(a, b)` is `trail_stars`' line. Checked against the
     old loops on 707k lines over three screens.
   - Circles: `oldskewlish_circle_steps(r)` yields `circle_step{x, y, stepped_down}`, the
     midpoint walk of `draw_circle`, `add_circle` and `draw_circle_outline`;
     `plot_mirrored` and `fill_mirrored_rows` are the four-way plot and the clipped row pair,
     which `jelly_ball`'s `plot4` and `fill4` were too. Checked on 4,464 circles.
   - Polygon fills: `quad_filler` is Marius Ellen's integer rule with its three presets,
     `clipped()` (3DCUBE, 3DL4A, 3DHEXASH), `unclipped()` (3DCUBESH, 3DHOLESH) and `u_vga()`
     (3D_13H, FIRECUBE), and `bas_3d` and both `solid_fills` are gone; checked on 400k quads.
     A rule of one's own is checked when the filler is made: ends or rows off the 320x200
     screen, or a rule that would draw from column 0 to a zero end, throw there. `fill` keeps
     the corners as two arrays, x and y, as the programs hold their `xp` and `yp`. The plan's
     `polygon_filler` is `retro_poly`'s one internal row loop, each of the 11 fills a shade of
     a pixel over it, so RETRO's names stay public; checked on 360k polygons, the throws
     included. `check_map_256(map, what)` is the map check, which had 2 copies, not 3.
   - Blurs: `mean_blur(screen, taps, decay, edges)` with `blur_4_taps` and `blur_8_taps`
     replaces `blur_4` and `blur_8`; `mean4_in_place(pixels, width, mean4_params, decay)` is
     the fires' four-tap mean in place, a tap off the screen reading 0, in `taller_fire`
     (twice), `fired_cube`'s `fadeout` and `trail_stars`. `taller_fire`'s `make_taller` is a
     decayed copy up a row, not a mean, and stays its own loop. Fire: `flare_bottom` and
     `copy_rows(to, from, width, first_row)` are the bottom rows' fuel and the copy to the
     screen of `gardhage_fire` and `firelogo`.
   - Passes over indices: `remap_indices(pixels, table)` with `attenuate_table(7, 10)`
     (`knot_splats`, `trail_stars`) and `decay_table(step)` (`phosphor_lissajous`); the own
     effects' decay passes are step 6's. `gather(dst, offsets, source)`, over any sized range
     of integer offsets, is the map lookups of `index_wormhole` and `bent_wormhole`. Every
     pass takes the pixels it writes first, and those that can throw check everything before
     they write, so a throw leaves the screen as it was.
   - Scrolls: `scroll_left(range, by)` and `scroll_right(range, by)`, 18 sites. The plan's
     `scroll_up(pixels, row_width)` is `scroll_left` by a row's width, one name for one
     rule. `text_mode_canvas::row(r)` hands out a row of cells, so the text scrollers scroll
     it, and `text_scrolling`'s `shift_left` is gone. `stretch_rows(rows, start, step, draw)`
     is STRSCR's differential sine, in `explorer_stretch` and `strscr_stretcher`.
   - RETRO's pixel: `put_pixel` is `draw_point_wrapped`, named for what it does to an x off
     the row; the ports' own RETRO pixel writes are step 5's.
   - Copper lists: `copper_list(screen, entry, lines)` installs a text screen's retrace hook,
     and removes it when it goes, and writes line s - 1 on scanline s, the last line to the
     screen's end; `finish_frame()`, once a frame's lines are written, puts the last line of
     the frame before on scanline 0. A class, not the plan's `show_copper_list(rows)`: the
     list remembers the frame before's last line. COPPER, COPPER2, COPPER3 and COPPER5 use
     it; COPPER5's own hook wrote its scanline 0 apart, and the list's last line it shows
     there now is black on every frame. COPPER7 keeps its hook: it writes a band every 16
     scanlines and resets scanline 0's colour with its text; so does TXTSCR2, whose colour is
     a formula of the scanline. `growing_band_colour(line)` is the growing bars of COPPER to
     COPPER3 and COPPER4, and `assets/copper_ramps.hh` their three ramps, COPPER4's two being
     COPPER3's and COPPER2's.
   - Tests: `tests/lib/test_lines.cc`, `test_circles.cc`, `test_quad_filler.cc`,
     `test_scroll.cc`, `test_pixel_passes.cc` and `test_copper_list.cc`, new cases in
     `test_retro_gfx`, `test_retro_poly` and `test_text_mode_canvas`; `test_bas_3d` and
     `test_text_scrolling` went with their code. 261 cases, every port's hashes unchanged.
     The review found no frame changed; fixed from it: the copper list's hook outliving it,
     a direction-flag caveat `hidden_lines`' doc had lost, unused locals and includes, the
     blur's doc on what a wrapped tap reads, `flare_bottom`'s negative rows, `decay_table`
     taking a negative step, the throws after partial writes in `gather` and
     `mean4_in_place`, `copy_rows`' argument order, and seven missing tests. Of 53
     mutations two are equivalent (16,384 cells hold no whole number of 80-cell rows, so
     the last row's bound cannot be off by one on them; and the walk draws from x to the end
     exclusive, so a fill's zero-length skip changes nothing); the other 51 are caught, five
     of them only after sharper tests.

   4e, done 2026-12-30: the pictures.
   - onyx_image first: an Autodesk Animator CEL/PIC codec (93a27c3), tested and pushed there, its
     6-bit palette widened as `from_vga6` widens it.
   - `assets/picture.hh`: one `picture{width, height, pixels, palette}` and
     `decode_picture(file)`, through the engine's `load_image` for PCX and CEL alike. Gone:
     `indexed_picture`, `decode_indexed_picture`, `decode_cel`, `oldskewlish_gfx::image`, and
     RETRO's hand-written PCX loader with `retro_image` and its test. `mask_effect`'s five
     maps load through onyx_image, which gives the bytes and palettes RETRO's loader read.
   - A picture converts to a `picture_view{width, height, pixels}`, as a string converts to a
     string_view. Every drawing function takes the view, so a sprite's pixels or a part of a
     buffer draw too.
   - `raster/pictures.hh`: `draw_picture(screen, width, x, y, picture, picture_params)` with
     `copy`, `keyed`, `or_keyed` and `add_saturated`, clipped on every side to the screen's
     columns and rows (its size over its width), and `copy_rect(to, from, width, rect)`.
     They replace:
     - u_vga's displaypic, putsprite and putback inside `bas_program`, which keep their
       throws for a place off the screen, the unit's precondition;
     - oldskewlish's DrawImage_c, DrawSprite_c and AdditiveDrawImage_c (`chaos_zoom`,
       `bob_snake`, `particle_flows`);
     - `ring_sprites`' keyed blit, `picture_fade`'s copy, and `gouraud_texture_cube`'s crop,
       drawn into its 270-wide texture, which clips it;
     - EFFECT2's and EFFECT4's PutPicture, as `bas_logo::put(screen, left, top)`, a view of
       the logo from its second byte, since their loop reads each row's columns 1 to 102.
     A sprite with no key that is or-ed in draws `or_keyed` with key 0, since or-ing a 0
     changes nothing. A key outside -1 to 255 now throws. `draw_image` and
     `draw_image_scaled` take a view.
   - `retro_color` speaks `dac_color`: `make_optimal_palette` takes and gives DAC entries,
     and `unscaled(colors)` is RETRO_LoadImage's palette, a picture's bytes read as 6-bit
     entries. The cube keeps its own points, since its parts' bounds reach 64. Its clamp of
     the input to 63 went with the old type: a `dac_color` holds no more, and `unscaled`
     throws for a byte past 63, where RETRO would have clamped it, so neither path differs
     silently. Every map RETRO's programs load is 6-bit.
   - Kept:
     - `bas_logo`'s own data: the programs read one byte past its 102x32 pixels, and its
       palette is declared in DAC entries, where a `picture` holds w·h pixels and 8-bit
       colours;
     - no `install_palette`: each install is one `set_palette(bas_logo::palette())`;
     - `dac_palette` takes the colours, `dac_palette(pic.palette)`, because `screen/` does
       not know `assets/`;
     - `explorer_stretch`, `logo_zoom` and `logo_smear`, which read the logo pixel by pixel
       into their own stretches, zooms and smears, and are not blits.
     The own effects' 9 offscreen buffers are step 6's.
   - Tests: `tests/lib/test_pictures.cc`, new cases in `test_bas_logo` and `test_retro_color`,
     the others moved onto the new calls; `test_retro_image` went with its loader. 268 cases,
     every port's hashes unchanged. The review found no frame changed: it compared the old
     blits and sprites with the new on 1.4M placements, the four operations with a per-pixel
     reference on 4M, and PutPicture on 1,314, and decoded the five mask maps and GFXFX2.CEL
     through onyx_image to the old loaders' bytes. Fixed from it: two long lines, the palette
     docs that claimed RETRO's read for any PCX (onyx_image skips a row's padding and reads the
     palette after its marker, where RETRO read the file's last 768 bytes, which the library's
     maps make the same), and two missing tests. Of 34 mutations, 32 are caught, three only
     after sharper tests; one is equivalent (a run of no pixels is drawn or skipped alike), and
     one changes `particle_flows`' own ceiling of 255, which no hashed frame's sums reach.

   4f, done 2026-12-30: euler, every row of §3.10 for the ports, decided without the user, as
   the goal asked.
   - Types as storage:
     - Bas's meshes: `mesh_point` is `euler::vec3i`, passed whole to `u3d_rotate`.
     - RETRO's model: a vertex is `{position, turned, screen}`, two `point3f`s and a `point2f`;
       a normal is `{direction, length, turned}` in `vec3f`s; the texture coordinates are
       `point2f`s. Its fills take `polygon_point{screen, c, uv, environment, normal}` and
       `light_point{direction, length, c, cintensity}`, and step their edges and rows as
       vectors, `at.uv += duv·times`.
     - `retro_turn` holds three `matrix<float, 3, 3>`: `of(angles)` takes each from
       `rotation_matrix3_x/y/z`, and `about_each(cosine, sine)` builds them from a cosine and a
       sine for `glowing_torus`, whose 0.7·sin is no angle's.
     - `oldskewlish_gfx`'s gradient colours are `vec3f`s. The positions and steps of
       `jelly_ball`, `particle_flows`, `exploding_particles`, the four metaball ports,
       `ring_sprites` and the stars (`trail_stars`, `logo_stars`, `rotating_starfield`,
       `parallax_stars`) are euler points and vectors, the steps `p += v·dt`.
   - Arithmetic:
     - RETRO's `rotate` is (Rz·Ry)·Rx, turned back by its transpose; `rotate_vertex` is
       Rz·(Ry·(Rx·v)); the face normals are a `cross`, the back-face test a 2D `cross`, the
       lighting a `dot` over the `length`s.
     - `raycast_tunnel`'s camera is (Ry·Rx)·Rz(−z), kept as a 3x3 matrix, its rays
       `rotation * initial`.
     - `dot`, `cross`, `length`, `length_squared` and `distance` in the metaballs,
       `cycled_plasma`, `palette_fade_plasma`, `checkerboards`, `bent_wormhole`, `ring_sprites`
       and `u3d_faces_front`, whose int16 cast stays outside.
     - `mandelbrot` iterates `z = z·z + c` in `euler::complex`; `chaos_zoom`'s turn is
       `complex::polar`; `bent_wormhole`'s spokes take `sincos`.
     - Gardhage's fire gradient (`retro_gradient`) and oldskewlish's `lerped_color` are the lerp
       of two points, a + t(b − a), IntLerp's own order.
     - `euler::clamp` under `x86_clamp`; `euler::min` and `max` in `mandelbrot` and `scale`;
       `saturate` in `retro_color`.
     - `std::numbers::pi` and its multiples are `euler::constants`' `pi`, `two_pi`, `half_pi`
       and `quarter_pi` in 22 files. The three degree sites (`floor_effect`'s field of view,
       `sine_curve`'s phases, `lit_metaballs`' ring) take `to_radians(degree)`.
     - The dweets' `A`, `C`, `S`, `T` and `N`, `mode_q_plasma`'s `abs` and `trunc`, and dweet
       uu16's `floor` are euler's scalar forms.
   - The runtime's x86 results, a row of §3.9 that 4a to 4e had left:
     - `x86_unsigned`: a double through a 64-bit int to its low 32 bits, as an unsigned cast
       gives on x86-64, 0 for no number or one past 64 bits;
     - `x86_clamp`: RETRO's `CLAMP`, `CLAMP128` and `CLAMP256`, both ends included;
     - `fixed16`: a 16.16 number in 32 bits, made by `of(whole)` or `from_bits`, its `+`, `-`
       and `*` wrapping as x86's ints wrap, its `/` truncating and throwing for 0 and for the
       one quotient past the range, its whole part by `floor()` or `truncated()`; and
       `float_to_fp16`.
     They replace the hand-written casts and shifts of `floor_effect`, `checkerboards`,
     `outlined_twister`, `index_wormhole`, `twist_scroller`, `lit_metaballs` and
     `attenuate_table`.
   - Kept, and why:
     - `twist_scroller`'s vertex `{y, z}` and `outlined_twister`'s `{x, y, color}`: a point's x
       and y would misname them; in the second, y is a shade.
     - `twist_scroller`'s circle, `rad·retro_sin(at)` and `rad·retro_cos(at)`: the program
       spells every angle through its own sine of 256ths, and one `polar` would split that.
     - The dweets' own expressions: u05's cross, the squared lengths of u07, u13 and u21, u24's
       dot, u20's polar steps, and the three dweets' turns. Each dweet transcribes its
       one-liner, which its card shows; only the shortcuts and u14's array, now a `vec3f`,
       changed. `M` and `P` stay `std::fmod` and `std::pow`: euler's check for a zero divisor
       and a negative base with a fraction, and throw in a checked build, where the dweets
       need C's result.
     - `knot_splats`' `std::min`, and `std::min` and `max` on indices and bounds: euler's differ
       on ties of ±0 and on NaN. u17's `std::fmin`: its NaN rule.
     - `raycast_tunnel`'s 16.16 in 64 bits, chosen against overflow; `dot_matrix_scroll`'s
       16-bit wraps.
     - `int_lerp`: euler's scalar `lerp` is `mix`, (1 − t)a + tb.
     - `tunnel_texture`'s theme ramps are the gallery's own, and step 6's.
   - The Debug cost. At -O0 every euler operation is a call, and the pixel loops make many.
     - The suite's Debug run took 6m55s at HEAD and 10m17s with these changes. The most was
       metaballs (9.8 s to 88 s) and FRACZOOM with `mandelbrot` (18.5 s to 75 s), then RETRO's
       fills (maskdemo +25 s, glenz +10 s) and `raycast_tunnel` (+7 s).
     - Part was a defect in euler, fixed there first (ddccdac). `x()` to `w()`, the variadic
       constructor and the conversions between vector kinds went through the checked
       `operator[]`, an `ENFORCE` per element, though their indices are in range by the
       vector's size. With the fix the run takes 9m21s: metaballs 46 s, maskdemo 47 s,
       FRACZOOM with `mandelbrot` 75 s.
     - The rest is the calls themselves. `mandelbrot`'s loop on its own takes 0.65 s in
       scalars, 3.0 s on `euler::complex` and 1.35 s with complex's functions forced inline,
       at -O0; at -O3 all three take 0.36 s.
     - Kept as decided: frames, not Debug speed, are what the plan holds the ports to (U1),
       and Release pays nothing. Whether euler should be cheaper at -O0, by forcing its small
       functions inline and reaching its storage without calls, is euler's question, open for
       the user.
   - Tests: `tests/lib/test_x86_conversion.cc`, new; `test_retro_model` and `test_retro_poly`
     moved onto the new types, with new cases for `retro_turn`. 276 cases, every port's
     hashes unchanged, the hash-check rows among them. The review found no frame changed: it
     compared the old rotations, products, crosses, dots and lengths with the new on 2M random
     cases, `mandelbrot`'s iterations over 100 frames, `retro_gradient` on 2.2·10^9 inputs, the
     constants' regroupings, and the degree sites over every angle the programs reach. Fixed
     from it: five long lines and two unused includes; `x86_unsigned`'s doc; `x86_clamp`'s
     order with its bounds crossed, now stated and tested; the 3x3 part of a 4x4 turn, written
     twice, now `without_translation` in `geometry/rotations.hh`; `fixed_point_time` through
     `float_to_fp16`; and doc nits. Of 55 mutations 54 are caught, five of them only after two
     new tests: a fill whose walk jumps the steps far off the screen draws what the steps one by
     one draw, for the texture, environment and normal fills along an edge and along a row;
     and the model's turn takes each angle about its own axis, where the ports turn all three
     alike. One is equivalent: `raycast_tunnel`'s hit does not depend on the ray's length,
     since its quadratic takes the length in, and a longer ray meets the wall at a smaller t.

   4g, done 2026-12-30: `oldskewlish_gfx`, the last library at the root beside `main.cc`, split
   by concept, as 4a said it would be once its parts moved, decided without the user, as the
   goal asked:
   - `raster/oldskewlish_gfx`: the backbuffer's `width` and `height`, `draw_circle`,
     `add_circle`, `draw_circle_outline` and `quadratic_sprite`.
   - `screen/oldskewlish_color`, namespace `oldskewlish_color` beside `retro_color`:
     `to_color`, `int_lerp`, the `palette`, the three gradients, `fade_palette_lerp` and
     `fade_palette_time`.
   - `runtime/oldskewlish_timeline`: the timeline. §3.9 calls it `timeline`, but out of the
     framework's namespace that would claim a general name in `demoscene`, so it takes the
     family's prefix, as `glibc_random` and `oldskewlish_int_random` do.
   The ten ports that used it include the parts they use; `bent_wormhole` takes the screen's
   size from `oldskewlish_x86`, as `particle_flows` and `bob_snake` do. Otherwise the code is
   unchanged.
   `test_oldskewlish_gfx` is split the same way, into `test_oldskewlish_gfx`,
   `test_oldskewlish_color` and `test_oldskewlish_timeline`, the same checks in 7 cases. The
   full suite passes, every port's hashes unchanged.

   The ports' scalar `std::sin`, `cos`, `sqrt`, `exp`, `round`, `fabs` and `atan2` stay, about
   100 calls, decided without the user after their question. euler's run-time forms of these
   forward to the standard library's, so the change would buy nothing, and it would cost:
   `euler::sin` of an `int` gives an `int`; euler checks `sqrt`'s, `log`'s and `pow`'s
   arguments in Debug, where the C programs took what libm gave; GCC folds `std::sin` of a
   constant at compile time and not `euler::sin`, which moved a pixel in `moire` (6e); and the
   ports read as the C they come from. §3.10's rows, where euler names the operation
   (vectors, rotations, `dot`, `length`, `clamp`, `wrap`, the constants), are done (4f).

5. **The ports' own code.**
   - Replace magic sizes and centres with the screen's size.
   - Turn hand-written clip-and-plot into `draw_point`.
   - Move the keys onto the `keys()` hook.
   - Replace the RETRO-cube and mode-13h-3D boilerplate with the shared helpers.

   Done 2026-12-30, decided without the user, as the goal asked.
   - Sizes and centres. A literal that is the screen becomes the screen's own number:
     - The `screen_effect` ports ask their screen: `screen().centre()`, `width()`, `rows()`.
     - The Bas ports name the mode-13h constants, `screen_width` and `screen_height`, as their
       Turbo Pascal layer does: their pages are sized by them, and `random` takes a word. Their
       centres come from `screen().centre()`.
     - The libraries name their presets: `retro_gfx` and `retro_poly` are `retro_320x240`'s
       size, `oldskewlish_gfx` is `oldskewlish_x86`'s, and `quad_filler` and `lines` are mode
       13h's.
     - Kept: the named sizes the ports already had, `width = <preset>.size.width` and the
       mode-13h constants, since they name the screen and several are compile-time sizes;
       `checker_plasma`'s assembler offsets, where 320 is inside other numbers; `credits_roll`'s
       `0xfe00`, row 254 of Mode Q; and every number that is the program's own, its formulas,
       coordinates, tables, pictures, rates and colours.
   - Clip-and-plot:
     - `draw_point` takes twelve sites: `jelly_ball`'s outline, the dweets' `SetPixel_c`,
       `tumbling_stars`, `parallax_stars`, ROT2's two, `word_scroll`'s words, `logo_zoom`, the
       mask's help and the text pixels of `dycp` and `dot_figures`.
     - Three take another shared form, each exact: `logo_stars` draws only where
       `get_index(at) < 40`, so the stars go behind the logo; `exploding_particles` takes
       RETRO's put pixel, `retro_gfx::draw_point_wrapped`, since an explosion at x = 320
       starts on the next row; `knot_splats`' 3x3 splat and `additive_blobs`' blob go through
       `draw_picture` with `add_saturated`, inside the tests that keep them on the screen.
     - Kept: `dot_wormhole`'s clip on its back page, the wormholes' map generators,
       `hidden_lines`' 16-bit offsets, `trail_stars`' whole-line rule, the loops whose stores
       never leave the screen (`pixels()` and `row(y)` serve loops), `oldskewlish_gfx`'s
       circle on a span, whose one caller would change three signatures, and RETRO's lines
       and dots.
   - Keys: done in step 1. No port overrides `update()`; 29 override `keys()`. Bas's
     `key_pressed` and `wait_key` stay, the Turbo Pascal layer's, fed by `bas_program::keys`.
   - Boilerplate:
     - `retro_model::project(scale, centre, eye = 250)` and `project_vertex(v, scale, centre,
       eye)` take the centre as a point, in RETRO's order, the 160, 120 default gone; the ten
       cubes, the mask, `tumbling_stars` and `glowing_torus` pass `screen().centre()`.
     - `u3d_angles` gains `advance(dx, dy, dz)`, each byte angle wrapping; the ten Bas ports'
       three byte members are one `u3d_angles`.
     - ROT2 turns through `u3d_rotate` on `wrapped_cos_tables()`, its SinTab being
       `u3d_sine_table()` entry for entry, and projects through `u3d_project`.
     - `u3d_tmap_project` is the projection 3D_TMAP1 and 3D_TMAP3 both carried, with the
       shade, in doubles and Pascal's round, as they had it.
     - Not done: a base for the RETRO cubes. Each is the five lines of a RETRO program on the
       shared `retro_angles` and `retro_model`, and stays a whole program.
   - Tests: 276 cases, every port's hashes unchanged. The review found no frame changed. It
     checked each preset against the literal it replaced, each clip test's rectangle against
     `draw_point`'s, ROT2's table against `u3d_sine_table()` and its turn term for term, and
     bounded ROT2's z below its eye on all 256³ angles. Fixed from it: `sine_curve`'s centre
     cast to float as the code around it casts, `retro_poly`'s row width checked against mode
     13h's, whose rows it also fills, and two doc comments. Of 47 mutations 43 are caught. Four
     survive, and none is a defect:
     - `logo_stars`' threshold of 40 against 39, 41 or 60: the stars' colours reach 33 and no
       logo pixel the stars cross lies between, while drawing over every pixel is caught.
     - `exploding_particles` through `draw_point`: the two differ only for an explosion at
       x = 320, which takes glibc's `rand()` at `RAND_MAX`.
     - `glyph_sine_scroller`'s last column and SCALE's last column, each exact by its size:
       the scroller has no reference frames, and SCALE's frames to the first Enter never show
       its picture's right edge leaving column 319.
6. **The gallery's own effects.**
   - Add `canvas_effect` (U12) and the `gallery/` rows of §3.9, and move the 46 effects onto
     them.
   - Replace hand-written loops with engine primitives, and hand-written math with euler's own
     rows of §3.10 (U5).
   - Do the style pass.

   Cut into six sub-steps, a commit each, decided without the user, as the goal asked: 6a the
   base, 6b the keys, 6c the themes, 6d the per-pixel loops and the drawing, 6e euler, 6f the
   style. The own effects have no reference frames, so a probe outside the suite, kept in the
   scratch area and never committed, hashes the 48 own effects (the 46 and the two stretchers)
   over 300 frames at 60 Hz, pressing Space, C, T, M, P, B, the arrows and R on the way. A
   sub-step whose frames must not change is checked against it. Where U5 lets a frame change,
   the effects that changed are listed here for the user to look at, with their pictures before
   and after in the scratch area.

   6a, done 2026-12-30: `gallery/canvas_effect`.
   - Its shape is `copper_stretcher`'s, the one base of the kind the gallery had: the canvas,
     `time()` and `reset_time()`; update() adds the frame's seconds to `time()` and passes them
     with the input to `step(delta, in)`; render() calls `draw()` and presents the canvas. It
     mirrors `screen_effect`'s update() and render(), both final.
   - 44 of the own effects moved onto it. Their `update()` is `step()`, their `render()` is
     `draw()` without the present, and `m_canvas` is `canvas()`. The 24 whose clock was the
     frames' seconds from 0, reset only to 0, read `time()`; the four whose clock runs faster or
     slower than the frames keep their own.
   - `rotate3d` and `warp_starfield` stay on `effect_base`: they draw on the viewport, not on a
     canvas.
   - `copper_stretcher` had one stretcher left, so it is folded into `strscr_stretcher`: its
     palette, its copper bars and B, and its status line, in their order.
   - Tests: the probe's 384 lines are the same before and after; the suite is unchanged.

   6b, done 2026-12-30: `gallery/keys.hh`.
   - `held_axis(in, minus, plus)` is 1, -1 or 0, so a value moves by
     `rate * delta * held_axis(...)` while its keys are held. The own effects' 188 one-key lines
     pair into 85 such lines, those that were bounded through `euler::clamp`; the eight pairs
     that also set a flag (`m_manual_control`, `m_auto_bounce`) set it inside
     `if (const float axis = held_axis(...); axis != 0.0f)`.
   - `held_plus_minus(in)`, a name added to §3.9's: the + and - keys, each the main row's or the
     keypad's, which nine effects read in four lines each.
   - `cycle(value, count, step = 1)`, with an overload for enumerations counted by their last
     value: the 73 counters written as `(v + 1) % n`, the mode and theme keys among them, and
     three that step backwards.
   - R calls `reset()` in every own effect that has R. 19 R handlers wrote out a part of their
     effect's reset, each a different part. Each `reset()` now does all of both, the state first
     and then what is built from it: four `reset()`s built the palette before they put the
     theme back (`environcube`, `phosphor_lissajous`, `spiral_twister`, `trans_glass3d`), so R
     through them would have kept the old theme's colours, as `environcube`'s R did. In
     `realtime_julia` R moves to the top of `step()`, so the frame after it starts from the
     reset `c` as the first frame does.
   - Not done: `held_arrows`. Its users are the ten spin steerings and the positions held in two
     floats; 6e makes the spin one helper and the positions `vec2`, and the helper comes with
     them.
   - Kept as they are: `fractal_landscape`'s W and S on the camera height, since the terrain
     lifts the camera above the 220 the keys stop at, and a clamp would pull it back down; and
     `realtime_julia`'s zoom keys, which multiply.
   - Open for the user: neutrino's input answers gamepad axes but has no axis of two keys. One
     there would serve games as well as the gallery; it is an engine API, so it is not added.
   - Changed, for the user to look at: the frames after R in seven effects. `sinmap`,
     `checkerboard3d`, `dypp_scroller` and `metallic_copper` now restart their clock on R;
     `phosphor_lissajous` and `environcube` also go back to their first theme's colours, where
     before R kept the theme C had picked (`phosphor_lissajous`) or its palette under theme 0
     (`environcube`); `realtime_julia`'s palette rotation restarts. Holding two opposite keys
     together now cancels; before, both steps ran, the second after the first's clamp.
   - Tests: a second probe case holds each key the own effects read, alone, two axes together,
     and for 150 frames each so that the clamped values reach their bounds; its 2256 hashes are
     the same before and after. Of the first case's, those before R are the same. The review
     matched all 94 new lines to their old pairs by script (keys, rates, bounds, flags), listed
     every write to the 55 clamped values, which all stay in range, and checked the 73 cycles
     and the 19 resets; from it came environcube's and realtime_julia's order, the include
     that sat inside an x86 `#if`, and the cycles it found left. Of 31 mutations, judged by the
     probe, 27 are caught. Three survivors are bounds no hold reaches (`glenz_vector`'s zoom
     floor, `strscr`'s top speed, `dot_tunnel`'s slowest flight), and one is equivalent:
     `checkerboard3d`'s palette does not read its theme, which picks the entries drawn.

   6c, done 2026-12-30: `gallery/themes`.
   - `set_palette_gradient(canvas, stops)`, through `palette_builder::ramp`: the entries from the
     first stop's to the last stop's, each band of a palette one call; the canvas's other entries
     are kept, since the canvas starts with the VGA palette and eight effects keep entries they
     never write. 62 calls.
   - `set_palette_curve(canvas, first, last, colour_at)` for the bands that are not straight: 40
     calls, with `power_ramp` (three channels `base + scale · t^exponent`; `sunset_flame` and
     `solar_gold` are the two Solar ramps that several effects share byte for byte),
     `sine_rainbow` and `hue_wheel`, and a lambda for the three free sines. A ramp that the loops
     counted from t = i / 255 runs from entry 0, and the background is set after it.
   - `palette_theme`, a span of stops: the 13 effects whose every theme is a gradient keep a
     constexpr table, so their palette is `set_palette_gradient(canvas(), themes[m_theme])` and
     its background; the others keep their `switch`, one call a case.
   - Not added: `cycle_theme`. It would be `cycle()` and the palette's rebuild, two lines that
     read plainly as they are.
   - Kept as they are: the palettes copied from DOS programs, which are 6-bit staircases (ROT10,
     ROT7, WAVY, STARS2 whole in `blinking_stars`, the bit-mixing tables whole in
     `multi_sprites`); `water_reflection`'s bank, built by reading colours back; the literal
     entries; the palette animations; and `rototunnel`'s, which a port shares.
   - Changed, for the user to look at: every palette is within 1 per channel of before on every
     entry, as the helpers round where the loops truncated, and writes the entries it wrote.
     `fractal_landscape`'s fog tables pick the nearest entry, so near-ties move: 2.4% of its
     pixels differ by more than 1, about a hundred by 40 to 73. The pairs are in the scratch area.
   - The review asked to rename the helpers after `palette_builder::ramp`; they keep their names,
     as `set_palette_ramp` is already the ports' integer ramp and `power_ramp` is a name decided
     in §3.9. Each gradient builds a 256-entry palette to read its colours from; that happens on
     a theme change only, and a way for the engine to set a canvas's entries from a builder is
     left for later.
   - Tests: the agents' three checks emulate the old loops and the new calls over all 106
     palettes: every entry within 1, the same entries written. The probe's theme case, 624
     frames of the 48 effects with c, p and space pressed, compared with 6b's: within 1 but for
     `fractal_landscape`. The review found nothing changed in behaviour; from it came
     `set_palette_curve`'s one-entry and reversed ranges, `hue_wheel` below 0, the empty stops
     left to the builder, the doc comments, the two dead entry-0 writes left, one comment for
     every theme table, and the theme count read from the table. Of 21 mutations, judged by the
     probe's frames, 16 are caught, and every helper's on an effect that draws it. The five left
     are two `hue_wheel` mutations on `moire`, whose hue theme the probe never shows (caught on
     `metallic_copper`), and the first stop's entry on `lens`, `checkerboard3d` and
     `bouncing_spheres`, which never draw that entry (caught on `waving_flag` and `pixelate`).
     The full suite passes.

   6d, done 2026-12-30: `gallery/pixels`. A survey found 127 hand-written loops in the own
   effects, far more than the review's 46; each got a decision, recorded with its pixels below.
   - `pixel_grid` is what the helpers write: a canvas's lock, or `pixel_rows` over an effect's
     own picture, which has the lock's `row()`, `width()` and `height()`; 47 of the loops write
     an own picture.
   - `shade_pixels(grid, [area], colour_at)`: every pixel of an area in reading order, the
     colour a palette entry, or `std::nullopt` to keep the pixel; `shade_blocks(grid, block, ...)`
     for the half-resolution fields and the mosaic. `fill_rows(grid, first_row, end_row,
     colour)`, of a colour per row or one colour. `copy_rows(grid, picture, first_row)` for the
     six copies of an own picture to the canvas, which copies as many rows as fit, as raster's
     `copy_rows` does between packed pictures; `remap_indices(grid, table)` runs raster's pass
     row by row, and `saturating_add` is the one add that stops at 255.
     `checker(x, y, cell[, cell_height])` floors, so the board goes on left of and above 0, with
     cells of 8, 16, 20 and 32 by 25; `checker(u, v)` on a plane.
   - `stamp(grid, at, footprint, write)`: a footprint of weights round an anchor, 0 outside
     the shape, each pixel under it `write(pixel, weight)`, clipped per pixel. The write rules
     (overwrite, add, saturate, add modulo 64, OR) stay lambdas at the effects.
   - `for_each_triangle_span(a, b, c, clip, span)` gives a triangle's rows by the canvas's
     `fill_polygon` rule (a test checks the two agree), for the triangles that texture or blend,
     which no canvas call does; `triangle_plane` reads a texture coordinate at a pixel's centre.
   - Not added: `hash2`. The survey found one two-dimensional hash, `pixelate`'s stars; a helper
     for one effect would only move its formula.
   - The decay passes are `remap_indices` with `attenuate_table` and `decay_table`, as in the
     ports, done here rather than in 6e since they are passes over pixels. `attractors`' and
     `dotmorph`'s SSE2 copies of the same pass went with them.
   - `checker` floors, throws for a cell not above 0, and refuses floats with a cell size, which
     would be cut toward 0. euler's arithmetic scalars (`clamp`, `min`, `max`, ...) were made
     `constexpr` upstream for `saturating_add`, at the user's word (euler 877f6fe).
   - The canvas draws the shapes that only overwrite: the plus splats are `draw_circle_fill` of
     radius 1, the same pixels; `waving_flag`'s and `field_lines`' discs are `draw_circle_fill`,
     which is fuller than their `d² <= r²`; `checkerboard3d`'s quads are `fill_polygon` of their
     two triangles each, since the wave bends a quad seen edge-on into a shape that crosses
     itself, which `fill_polygon` refuses; the glows and axis runs are `draw_line`; `pixelate`'s
     and `strscr`'s status lines are `draw_text`, the same pixels. `glenz_vector`'s and
     `linedance`'s lines are `zingl_line_pixels`, the line rule they wrote by hand.
   - Kept: loops that read back what they write in an order that matters (`shade_bobs`'
     random decay, the fire, the water's wave pass), `rotozoom`'s stepped u and v, the water's
     float height fields, text drawn into an own picture, `field_lines`' SSE path, and the
     shapes whose rule no helper has (the column gradients, the dotted ring).
   - The survey also found defects in the loops; they are fixed in the commit after this one,
     recorded below.
   - Changed, for the user to look at, with pictures before and after in the scratch area:
     - `trans_glass3d` and `glenz_vector`: the shared edges of their triangles are no longer added
       twice, which drew bright seams across the glass, and no column 0 is lit left of a shape;
       `glenz_vector` fills its facets at the projected positions, its lines as they were.
     - `environcube`, `texture_cube` and `checkerboard3d`: their edges follow the canvas's rule,
       and the textures move by up to a texel; `texture_cube` no longer drops a row of a facet
       that is nearly flat.
     - `waving_flag`'s finial and `field_lines`' charges: the canvas's disc, 61 pixels against 49
       and 129 against 113.
     - `attractors`' splats, `dot_tunnel`'s and `gravitational_well`'s dots: drawn in part at
       the screen's edges, where the old clips dropped them whole. `dotmorph`'s dots are
       clipped the same way, though no probe frame has one at an edge.
     The other 38 own effects are byte-identical over the probe's frames.
   - Tests: `tests/lib/test_pixels.cc`, eleven cases, among them the triangle spans against
     the canvas's `fill_polygon` on five triangles, pixel for pixel. The probe's frames, held
     keys and themes, compared with 6c's: nine of the effects above changed, the other 39 the
     same. A new probe case taps each of the 29 keys the own effects read, then again in
     reverse, and compares 58 frames of each of the 48 effects with the same run on 6c's
     effects: it found those nine and `gravitational_well`, a dot's two pixels on the bottom
     row in 7 of its frames, and showed `dotmorph`'s trails, which no other case turns on, the
     same. The review found one defect, a huge triangle's first row making the span loop run
     for ever, now refused; from it came the doc comments, `checker`'s refusals, `glenz_vector`'s
     corners, `copy_rows` and the grid's `remap_indices` (named and shaped as raster's), the
     clip from the lock's size, the one `saturating_add`, the footprints' names and the
     unused includes. `shade_pixels` and `shade_blocks` keep §3.9's names. Of 20 mutations,
     18 are caught by the helpers' tests or the probe; the other two, a block's column step
     taken from its height and `dotmorph`'s decay, are caught by a non-square block case and
     by the key sweep. The full suite passes.

   The survey's defects, fixed 2026-12-30 in a commit of their own, each in an own effect. The
   ones in the loops 6d replaced (the double add, the stray column 0, the nearly flat row, the
   stamps' clips, a dead guard) went with 6d.
   - `lens`: the rim's right column and bottom row, 34 of its 200 pixels, were never drawn; its
     area now reaches the radius on every side.
   - Truncation toward 0 where the floor is meant: `rotozoom`'s and `rototunnel`'s texel 0 was
     two texels wide where u or v crosses 0; `xor_patterns`' column and row 0 too, under a
     negative pan; `field_lines`' traces were plotted on row or column 0 between -1 and 0
     instead of stopping; `sinmap`'s texture went one pixel past its left and top edges; the
     wormhole's dots piled onto column or row 0.
   - `metallic_copper`: the floor's first row reflects the copper's last, as a mirror does.
   - `liquid_metaballs`: the balls' cache held 8, whatever their number; it holds them all.
   - `linedance`: each end was clamped to the screen, which bent the segments that leave it;
     the line is clipped pixel by pixel.
   - `blinking_stars`: the meteor's streak pointed ahead of its head.
   - `multi_sprites`: the sine table's lap was 255 steps, so each sprite stalled a step a lap.
   - `fractal_landscape`: a band's highest heights wrapped to its darkest colour (the shallow
     water, the tops of the grass and the rock, the snow above 229); they take its last.
   - Kept as cosmetic: `vectorballs`' 8 boundary pixels at whole radii (float rounding) and
     `spiral_twister`'s 27 rows for a thickness of 26. The `160 + int(v·inv_z)` projections go
     with 6e.
   - Tests: the probe's three cases and the key sweep against 6d's: ten of the effects changed,
     the other 38 the same, `liquid_metaballs` among them, and `rototunnel` and `xor_patterns`,
     whose coordinates stay above 0 in the probe's frames. The pictures, before and after in
     the scratch area, show the lens's 34 rim pixels, the copper floor's rows 155 and 175 (the
     first row reflects where the copper reaches it), the light shallow water, the streak
     behind the meteor and the line dance's curve leaving the top. The full suite passes.

   6e's survey of the own effects' math found more defects, fixed 2026-12-30 in a commit of their
   own before 6e, so that 6e's helpers are exact against them. All are in own effects; no port
   changed. Where a fix left a choice, it was made without the user, as the goal asked:
   - Projections: the `160 + int(v·inv_z)` sites, eleven effects' columns and rows, truncated
     toward 0, so everything left of or above the centre sat a pixel off; they take the floor of
     the sum. `glenz`'s edge lines now run through the pixels its facets' corners fall in.
   - `voxel` read past its height map when the camera crossed y = 0 going -y: its rows are masked
     as its columns were.
   - `gravitational_well`: 69 of its 160 particles had a z offset of 1.5e19 (an unsigned
     subtraction) and drew on one pixel, through an undefined conversion; they are in the disk.
   - `environcube` culled on the view-space normal, an orthographic test under a perspective
     projection, and drew back faces on top in 112 of 900 orientations; it culls on the winding
     of the projected corners, as `texture_cube` does.
   - `uv_deformations`' swirl: its depth reached 0 and below near the centre, which mirrored the
     texture and passed 2³¹ in an undefined conversion; it is held above 1e-7, which changes only
     those pixels. Its angle map gave 120 texels a turn of a 64-texel texture, a seam at the
     angle's cut; it gives 128.
   - Depth cues ran backwards in `rotate3d` (the far dots larger and brighter) and `dots_wave`;
     now the nearer, the larger and brighter.
   - `dotmorph` showed the first half of each shape (a hemisphere at its 2048 dots, a quarter at
     1024), its cube had 192 distinct dots, and its glow never fired. Each shape spreads its
     parameter over the active dots and is rebuilt when + or - changes their number, the cube's
     dots lie on a lattice inside each face, and the depth's palette reaches 255 at the nearest.
   - `waving_flag`'s perspective divided about the top-left corner; it divides about the centre.
   - `water_reflection`'s and `spiral_twister`'s speed keys scaled the whole phase, `time()·speed`,
     so a key jumped the picture more the longer the effect had run; each phase is integrated.
   - `xor_patterns`' product overflowed an int after a minute or two of panning; the factors are
     reduced modulo 2¹⁵ first, which keeps every bit the picture reads.
   - Clocks: `canvas_effect::time()` summed the frames' seconds in a float, which ran 5.5% fast
     from 2.3 hours and stopped at 72.8; it sums in a double and still returns a float. The 18
     phases, scrolls and positions that grew without bound wrap by the period they are read at
     (`linedance`'s rates share none, so its clock is a double too), and so does `rotozoom`'s
     pan, which the survey missed.
   - The steered spins and three speeds (`rotozoom`'s and `spiral_twister`'s turn, `rototunnel`'s
     roll) grew without bound while a key was held; each is bounded at ±8 a second, at most a
     7.6° turn a frame on each axis.
   - Truncations where the floor is meant: `fractal_landscape`'s texel 0 two texels wide, its
     horizon held on row 100 and its heights near the horizon on its row; `voxel`'s heights;
     `metallic_copper`'s bar tops; `blinking_stars`' tail; `waving_flag`'s highlight; the rows of
     `linedance`'s transposed copy.
   - `pixelate`'s light had length 0.9994 and its shade was truncated, so the chrome's top entry
     was never drawn: the light is a unit vector, and the shade is cut into the ramp's 48 entries
     in equal bands.
   - `wavy_ribbon` stepped its waves on the 120 Hz update, two entries a displayed frame; it steps
     once a 60 Hz frame, as WAVY.PAS stepped once a retrace.
   - R: `lens`, `shade_bobs` and `attractors` kept their phases or spin; they reset them. Also
     `strscr`'s W cycle never reached 0.5; `water`'s rain lost the time past each drop; the lens
     card gave Δp as (R - z)/2 where the code uses 0.45; `attractors` claimed a depth cueing it
     does not do; a condition in `bouncing_spheres` that was always true is gone.
   - Tests: `time()` after three hours of 1/120 s steps, 114.7 s off before; the lens card's
     formula. The probe against 379ca331: 28 of the 48 effects changed in its frames, 35 with keys
     held and 35 in the key sweep. Every change traces to a fix; a build with the old clock
     separated the clock's share. The pictures, before and after, are in the
     scratch area. The full suite passes.

   6e, done 2026-12-30: euler and the 3D and surface helpers. The own effects' hand-written math
   is euler's, and the code that the effects repeated is one helper each:
   - `spin` (`gallery/spin`): an orientation turned each step by an angular velocity about the
     velocity's axis, the arrows steering it 2 a second for each second held and each component
     kept within ±8. The 13 spin blocks were one block verbatim, the initial velocity aside.
   - `gallery/view3d`: `perspective(p, perspective_params)` gives `centre + (x, y) · scale`,
     `scale = focal / (z + camera)`, and nothing below `min_depth` (14 effects);
     `back_to_front(depths)`, the painter's order as `std::sort` gives it (5); `face_normal`
     (3) and `faces_viewer`, a screen triangle's winding (2).
   - `gallery/surfaces`: `shade_sphere(grid, area, centre, radii, colour_of)`, each pixel of an
     ellipse coloured from a sphere's normal there (5); `blinn_phong(n, blinn_phong_params)` (5);
     `floor_uv`, a floor below a horizon (2); `height_map`, 256 by 256 cells that repeat, with
     `nearest` and `bilinear` (2).
   - `orbit(t, orbit_params)` (`gallery/orbit`): a point whose coordinates each swing on a wave of
     their own (14 effects); and `held_arrows(in)` in `gallery/keys.hh` (20).
   - The rest is euler's own: `sin`, `cos`, `sincos`, `atan2`, `sqrt`, `pow`, `exp`, `round`,
     `abs`, `min`, `max`, `clamp`, `saturate`, `mod`, `wrap`, `wrap_positive`, `lerp`, `mix`,
     its constants and angles, `vec2`, `vec3`, `point2`, `point3`, `complex`, `length`,
     `distance`, `normalize`, `reflect`, `cross`, `dot` and the rotation matrices. A survey
     catalogued 489 sites; 422 are replaced, and 20 calls it missed (`lens`' and the field lines'
     square roots, `dotmorph`'s √5, `environcube`'s powers, the fire's bell, the stretchers'
     rounding), with the gallery's own helpers, which it did not survey: the themes' sines,
     powers, floor and 2π, the tunnel texture's sines and clamps, and the launcher's two bounds.
   - Deviations from §3.9, decided without the user, as the goal asked:
     - `orbit` takes two `orbit_axis` of a centre, an amplitude, a rate, a phase and a wave,
       instead of `orbit(t, centre, amplitude, rate, phase)`: a cosine is not a shifted sine in
       floats, so each axis names its wave.
     - `perspective` does not pass through `euler::projective3`, whose `point()` divides
       `(x·f)/z` where every site multiplies `x·(f/z)`.
     - `for_each_sphere_normal` became `shade_sphere`: each of its five users writes one entry a
       pixel from the normal, and three of them cut the area to the screen by hand. As a
       `shade_pixels` over the ellipse it clips to the grid as the other writers do, and takes
       their name.
     - `depth_shade` and `ring_index` are not added. The 15 depth-to-colour maps have no two
       forms alike (truncating the product or the sum, a fog, a bank's level, a ring count), and
       each is one `euler::clamp` line already; the 14 ring patterns share only `int(d · k)`.
   - Left as they are, 64 of the survey's sites: the integer ROT7 and ROT10 projections, the
     terrain column maps, the mixes, floors and orbits that would round, pairs of unrelated
     scalars, `std::lround` (euler has none) and `std::min` of a list.
   - The survey was wrong in three places: it counted `moire`'s table as exact (above); it put
     `floor_uv`'s horizon on the row above the floor, where both users start the floor on it;
     and it kept `multi_sprites`' truncated centre, which the defect fixes had already floored.
   - Changed, for the user to look at, with the pictures before and after in the scratch area:
     - `metallic_copper`'s bar profile reads `half_pi` where it read 1.5708: 2 to 14 pixels a frame
       on the bars' edges, a palette step each; in the neon theme, whose palette jumps from cyan
       to magenta, two pixels of one sweep frame change colour.
     - `vectorballs`' normals divide by the radius where they multiplied by its reciprocal: one
       pixel in 3 of the held frames.
     - `moire`'s sine table: GCC filled it at compile time with correctly rounded sines,
       libstdc++'s `std::sin` being a builtin, and other compilers at run time; through
       `euler::sin` it is the C library's under every compiler. In the mode only the key sweep
       reaches, one pixel of 7 sweep frames is the next palette entry, cyan (0, 246, 255) to
       (0, 252, 255).
     - Corners nearer than a projection's `min_depth` are left out with their faces, where five
       effects drew them at a scale of 1 and `rotate3d` divided by any depth; a point at
       `min_depth` itself is projected, where four effects skipped it (`dots_wave`,
       `phosphor_lissajous`, `vectorballs`, `warp_starfield`). Their cameras keep every shape far
       behind those depths, so no frame has one.
   - Tests: `tests/lib/test_keys.cc`, `test_orbit.cc`, `test_spin.cc`, `test_surfaces.cc` and
     `test_view3d.cc`, 25 cases with values checkable by hand, and a static check that an
     unqualified `perspective` call picks the gallery's over `euler::perspective`. Of 19
     mutations of the helpers, all are caught. The probe against 93962f76: the three effects
     above change, `metallic_copper` in all three cases, `vectorballs` in its held keys and
     `moire` in the sweep; the other 45 are the same in every frame, held key and swept key, and
     the themes case is the same before and after the gallery helpers moved onto euler. The
     review replaced `for_each_sphere_normal`'s hand-cut boxes with `shade_sphere`, took the
     catalogue's missed calls and `moire`'s table onto euler, and corrected two comments. The
     full suite passes.

   6f, done 2026-12-30: the style pass, decided without the user, as the goal asked. The own
   effects, their cards' registrations and the gallery's sources are written as neutrino and the
   ports write:
   - A template's name and its `<` take a space, `static_cast <std::uint8_t>(...)`, about 1,600
     of them in 83 files; the fixed-width integers and `size_t` are `std::`'s, about 630.
   - Every source's includes run its own header, the other quoted headers, then neutrino's,
     euler's and the standard library's, each group sorted; 57 files, the ports' among them, had
     a group out of order or two kinds in one. 43 files gained the 72 standard headers whose
     names they use (`<cstdint>` and `<cstddef>` above all), and 19 included headers they no
     longer used. `field_lines` takes `<cstddef>` and `<cstdint>` outside its x86 block, where
     its scalar path sees them too.
   - 19 lines past 120 characters are wrapped; none is left in the demo.
   - Tests: `test_keys.cc` covers `held_axis`, `held_plus_minus` and `cycle` (integers,
     unsigned and enumerations), and a new `test_themes.cc` the gradients (the entries written
     and kept, the refusals), the curves, `power_ramp`, `sine_rainbow` and `hue_wheel`. Of 12
     mutations of the two helpers, all are caught. The probe's frames and themes are the same as
     6e's, byte for byte; a script checked that outside comments and strings nothing changed but
     spacing and `std::`, apart from the wrapped lines, three declarations that became
     `const auto` of the same type and the includes. The full suite passes.

7. **Docs.**
   - Add a "how a port is written" section to `demos/demoscene/README.md`.
   - Point `docs/archive/demoscene_plan.md` at the new layout. The website is left for its own cycle.

   Done 2026-12-30. The README's §5, "How a Port Is Written", shows where the code lives, how
   a port is a `screen_effect` on its display (or a `bas_program`), how a card registers its
   effect, what the hash tests check, and the own effects' `canvas_effect` and helpers. The
   rest of the README was corrected to the code: §2 named a `vga_canvas` that no longer
   exists, euler's `make_polar_curve` and SLERP, which no effect calls, and anti-aliased
   primitives for the whole gallery where two effects use them; the controls named number
   keys that jump to an effect, which the gallery does not read, and left out the cards'
   keys and Escape. `docs/archive/demoscene_plan.md` says which of its names are gone and where
   their code is now.

## 6. Defects found by the reviews

These are fixed before step 1 (U8), in commits of their own. A fix to a port leaves its frames
as they are. A fix that changes how an own effect looks is recorded after the user has looked
at it (U5).

Status, 2026-12-29: all of §6 is fixed, and no port's frames changed.
- 6.1, 6.2, 6.3, 6.6 and 6.7: db1a21a1, 583a56d0, 89b73051; no own effect's hashes changed.
- 6.5, 6.8 and 6.4's warp streaks: 8991fc04, committed after the user looked at them before and
  after. The own effects' frames are hashed by no test, so a look is their only check.
- 6.4: 84d1e3e4. The user chose a 60 Hz step clock in `update()`, the ports' `retrace_clock`
  at 60, which runs what one 60 Hz frame drew; `render()` only presents. At 60 Hz the eight
  effects draw the same pixels as before.

### 6.1 Libraries and ports

- **`retro_gfx.cc`:** `draw_fire_line` (`:123-131`), `blur_4` and `blur_8` (`:133-140`) never
  check the buffer's size, so a span shorter than 320x240 is read or written out of bounds.
  `draw_line` throws in the same case. Every caller passes 320x240 today.
- **`plasma/table_plasma.cc:62-66`:** `set_dac` does not keep the low 6 bits, as
  `mode13h_program` does. A component of 64 or more throws in `from_vga6`, where the VGA wraps
  it, and the doc comment promises the DAC's behaviour.
- **`plasma/palette_fade_plasma.cc:61`:** `int32(t / 100·65536)` overflows after the card has
  run 55 minutes, which is undefined. `x86_int` gives what the x86 build gave.
- **`retro_program.cc:39-40`:** the letterbox assumes a viewport wider than 4:3. On a narrower
  one the picture is wider than the viewport, and x goes negative.
- **Dead or misleading code in the bases:**
  - `mode13h_program.cc:15` sets the VGA palette, which `indexed_canvas::create` has already set.
  - `oldskewlish_program.cc:13` calls its table `vga_palette`, but it is not the BIOS palette.
  - `retro_model.cc:548-550` copies `check_map` with another error text.
  - Six of `retro_poly`'s fills index the buffer by hand, beside its `pixel()` helper.
- **Not defects, on a second look:** `retro_gfx::blur_edges::clamp` is `blur_8`'s default and
  `blur_4`'s rule, and `wrap` is passed by `gardhage_fire` and `firelogo`.
  `text_mode_canvas::set_cursor_start`, `set_cursor_end` and `set_attribute_palette` are the
  card's VGA registers (decided with the card), not dead code.
- **euler (upstream):** `dda::rectangle<T>::clip_line`, the Cohen–Sutherland clip its comment
  names and `dda.hh`'s example calls, is declared but defined nowhere. So the clipped
  `line_iterator` constructor fails to link (`undefined reference`). `line_iterator<int>` has no
  clipped constructor, so the generic template's integer branch is never reached. Fixed in euler
  06464bc (pushed): `clip_line` is defined (Liang–Barsky, edges included, ends kept inside),
  `line_iterator<int>` takes a clip rectangle, and the module's doc names what exists. It is
  tested, with mutations, in GCC Debug and clang-18 Release.

### 6.2 Hints and keys that do not do what they say

All are in the gallery's own effects.

- **`water_effect.cc`:** the hint says "Up/Down: Viscosity" (`:302`), but the code reads W/S
  (`:228-229`).
- **`pixelate_effect.cc`:** "Up/Down: Block Size" (`:607`) sets `m_manual_size` (`:209`,
  `:212`), which nothing reads.
- **`field_lines_effect.cc:422-424`:** "Space: Randomize" calls `reset_charges()`, which writes
  four fixed positions; `update()` overwrites them from the time on the next tick. Space does
  nothing visible.
- **`radar_sweep_effect.cc:341`:** "Space: Add Blips" puts back the initial seven contacts.
- **`bounce/bounce_effect.cc:36`:** "C: Color Theme": `bouncing_spheres` reads no C key, and
  `m_theme` is never read. Its `m_floor_y` initialiser is dead as well.
- **Arrows that are only Up and Down:** `bobs/bobs_effect.cc:36` ("Adjust Speed"),
  `mesh_distort_effect.cc:312` ("Frequency"), `dot_tunnel_effect.cc:239` ("Sway Sway", with the
  word doubled) and `gravitational_well_effect.cc:377` ("Orbit/Pitch": there is no pitch).
- **`xor_patterns_effect.cc:221`:** "Arrows: Pan" does nothing in mode 0, which never reads the
  pan.
- **`dotmorph_effect.cc:376-377`:** the hint leaves out C and R, which both work.
- **`plasma/multi_wave_plasma.cc:87-88`:** a held Left or Right steps the cycle speed every
  120 Hz tick, so it runs from 2 to 10 in 67 ms. The other effects scale held keys by the time.
- **`blinking_stars_effect.cc:242`:** Space cycles three sky modes, but mode 2, "Galactic
  Cluster", has no code and draws mode 0.

The user chose to remove the promises that have no code behind them, rather than write it: the
block size keys in `pixelate`, Space in `field_lines`, C in `bounce`, the third sky mode in
`blinking_stars`, and the pan in `xor_patterns`' mode 0 (the hint names the modes that pan).
`radar_sweep`'s Space is called "Reset Contacts", which is what it does.

### 6.3 Reset that does not reset

- **The palette before the theme:** `reset()` repaints the palette with the old theme, then sets
  the theme to 0, in `water_effect.cc:177-186`, `rotozoom_effect.cc:185-196` and
  `bump_effect.cc:220-229`. After R the old palette shows, and the next C skips a theme. A
  search for the same order found five more: `field_lines`, `metaballs/liquid_metaballs`,
  `tunnel/rototunnel`, `radar_sweep` and `vectorballs`. (`checkerboard3d` has the order too,
  but its palette does not read the theme.)
- **`dots_wave_effect.cc:211-218`:** R sets theme 0 without repainting, and copies `reset()`.
- **`fire/convection_fire.cc:211-216`:** R sets four parameters, but not the time or the heat
  buffer; `reset()` exists. `reset()` itself leaves the simulation's clock and the fuel's
  generator where they are.
- **`water_effect.cc`:** the rain timer is a function-local `static` (`:197`), shared by every
  instance and not reset by R; R leaves the generator where it is as well.

### 6.4 Simulation in `render()`

- `water_effect`'s wave step and the decay passes of `attractors`, `dotmorph`, `linedance`,
  `wavy_ribbon`, `dots_wave`, `phosphor_lissajous` and `radar_sweep` run once per displayed
  frame, so their speed follows the display's rate (60 Hz, 144 Hz).
- `stars/warp_starfield.cc:155-156` stores each star's last projected point in `render()`, so a
  streak spans one displayed frame. After a viewport change the first streak starts from the old
  viewport. Fixed with 6.8's respawn: a streak is drawn from where the star was a 60th of a
  second before, from its speed, in the viewport drawn, so nothing is stored.
- `wavy_ribbon_effect.cc:180` copies the table it erases by in `render()`.
- Moving them into `update()` puts them on the fixed tick. It changes these effects' hashes,
  which are their own. Decided by the user: a 60 Hz step clock in `update()`, so that they
  look as they did at 60 Hz, rather than every 120 Hz tick with rescaled decays, or the decay
  alone scaled by the tick.

### 6.5 Pictures that come out wrong

All are in the gallery's own effects, so their fixes change frames and wait for a look (U5).

- **Shading by multiplying a palette index.** The palette is split into banks or zones, so a
  scaled index lands in another bank's colours instead of a darker one:
  - `texture_cube/texture_cube.cc:309-310`: dim faces of the cyan and ruby textures turn gold.
  - `uv_deformations_effect.cc:283-284`: distant cyan checks turn gold.
  - `fractal_landscape_effect.cc:279-282`: distant grass turns into water and snow into rock.
  - `dot_flag/waving_flag.cc:266-269`: the crest highlight crosses into the next ramp.
  The fix shades inside the index's own bank. `fractal_landscape`'s zones are not ramps from
  dark to bright, so its fog takes the nearest palette entry to the fogged colour instead.
- **`environcube_effect.cc`:**
  - It is not environment-mapped. All three corners of a face get the same (u, v), from the
    face's normal, so each triangle is one flat colour (`:417-430`).
  - The octahedron's 8 triangles and 13 of the hex ring's 16 are wound inward, so the cull keeps
    their far faces (`:110-131`).
  - The hex ring's caps have 2 of the 4 triangles a hexagon needs, which leaves holes.
- **`dot_tunnel_effect.cc:177-183`:** the rings are drawn by index, not by depth, so after the
  first wrap the far rings are drawn over the near ones.
- **`pixelate_effect.cc:299`:** the star twinkle adds the time to a hash near 1.6·10⁷, where a
  float steps by 0.5 to 1, so the stars jump instead of fading.
- **`field_lines_effect.cc`:**
  - Its SIMD guard (`:13`) differs from `attractors`' and `dotmorph`'s.
  - Its SSE path uses `_mm_rsqrt_ps` and its scalar path 1/√, so its frames depend on the build.
  - `trace_line` (`:186-189`) ends lines only at charges 1 and 3, by index.
- **`trans_glass3d_effect.cc:330-341`:** the painter's sort cannot change a pixel. The blend,
  `min(255, cur + tint)`, gives the same result in any order.

### 6.6 Words that are wrong

- `water_reflection_effect.cc:312`: the card's formula says `j / 20` and `j / 25`; the code
  uses 18 and 22.
- `spiral_twister/spiral_twister.cc:36`: "logarithmic" spiral; it is Archimedean.
- `sprites/multi_sprites.cc:43`: "bouncing" sprites; none bounce.
- `stretch_scroll/strscr_stretcher.cc:94`: "EFFECT 40 OF 40"; the gallery has 58 cards.
- `copper/metallic_copper.cc:46, 66-75`: ten bars are given a `base_color`, each named in a
  comment, and nothing reads it.
- `gravitational_well_effect.cc:266-267`: the comment says ROT7 rounds; the code truncates.
- `tunnel/rototunnel.cc:22`: still names oldskewlish as an origin.
- `README.md:62`: "anti-aliased" for `second_reality_wormhole`, which draws aliased points.
- **Own effects that read as ports.** `dypp/dypp_scroller`, `stretch_scroll/strscr_stretcher`
  and 16 top-level own effects name a Pascal program, 7 of them as "Reconstruction of …".
  They run on dt with the gallery's palettes and keys, and no reference run exists for them.
  Their docs should say "the gallery's own, after …".

### 6.7 Dead code and includes

- Written and never read: `m_time` in 7 effects, `m_sim_time` (`attractors`), `m_nebula_time`
  and palette entry 201 (`blinking_stars`), `m_auto_morph` (`dotmorph`, never set false),
  `metaball::vel` (`metaballs/liquid_metaballs`).
- Wasted work:
  - `dots_wave` evaluates 850 dots for a 729-point grid.
  - `mesh_distort` rebuilds a static scene every frame.
  - `vectorballs` and `bounce/bouncing_spheres` compute a constant per pixel.
  - `tunnel/rototunnel` builds texture 0 twice.
- Dead tests: `strscr_stretcher.cc:211` (`px + 1 < w`) and `pixelate_effect.cc:541`
  (`count > 0`).
- 20 unused includes in 15 files. Three are missing: `<array>` in `moire_effect` and
  `water_reflection_effect`, `<cstdio>` in `pixelate_effect`. clang-tidy's
  `misc-include-cleaner`, run over the 220 sources, found more: 46 unused includes, and 168
  standard names used without their header in 74 files (118 includes). Names from neutrino and
  the gallery keep coming through the gallery's own headers.

### 6.8 The defects found before

- `stars/warp_starfield.cc`: a respawned star's first streak starts from a point projected at
  focal length 250 about a fixed (320, 200) (`:74-76`). Drawing uses 260 about the viewport's
  centre (`:116-118`).
- `julia/realtime_julia.cc:152-155`: the palette timer is reset to 0 instead of having 0.02
  subtracted. On the 120 Hz tick the palette cycles 40 times a second, not 50.

## 7. Not in this plan

- **Cards stay as they are.** None are merged, dropped or added.
- **The engine changes only for its gaps.** neutrino gets what U13 picks, and onyx_image a
  codec (U9). `retrace_clock` would be another candidate for neutrino, but after step 1 it
  has a single user.
- **The `make_*` factories stay.** Each of the 84 is a one-line function that lets a class stay
  in its source's anonymous namespace.
