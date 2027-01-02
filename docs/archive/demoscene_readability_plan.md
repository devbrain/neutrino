# Demoscene readability plan

Status: decided 2027-01-01 (§4: R1, R3, R4, R5 by the user, each as recommended; R2 and R7 with
R1). The user set the goal "perform the plan" the same day, asking for no questions: the
catalogue's review pass (§3.2) is done without them, and its changes are listed there. All its
steps, 0 to 6, are done.

## 0. Goal

The user, 2027-01-01: the gallery has two prime values, (1) nostalgia, the recreation of these
effects, and (2) education, of utmost importance: "the human who want to learn how the thing
work, will read the sources of the effects and understand the things behind them — so as few
distractions as possible". Names must not send a reader to a search engine (`bas_logo`,
`kewlaard_logo`, `retro`). Methods that do essentially the same job are to be one.

Since f1fec1c2 the status bar names the running program's source file, so a file's name is the
first thing a curious viewer sees, and its top comment the second.

Sources: four read-only reviews on 2027-01-01, one of the libraries (`gallery/`, `geometry/`,
`pictures/`, `raster/`, `runtime/`, `screen/`, `text/`) and three of `effects/` in alphabetical
thirds. Their counts were greps over `demos/demoscene`. Claims marked *(checked)* I confirmed
against the code; the rest are the reviews' and get checked in their step.

## 1. Already decided (recap)

From `docs/archive/demoscene_unification_plan.md` unless said otherwise:

- **U1: the ports' frames stay exact.** Every port hash stays; the reference runs cannot be
  repeated. Every rename and move below is frame-neutral, and the tests prove it.
- **U5: the gallery's own effects may change** when hand-written code becomes a shared
  primitive; their hashes are re-pinned after a look.
- **U4: ported APIs take neutrino names, the original name in the doc comment.** **U6:
  libraries are laid out by concept, not by origin** ("grouping by origin is the pile of
  ports"). In practice step 1 and step 3 kept family prefixes inside those decisions
  (`retro_320x240`, `oldskewlish_x86`, `retro_deltatime`, `oldskewlish_milliseconds`,
  `retro_below`, `u3d_*`, `quad_filler::u_vga()`, `zingl_line_*`, `dahl_line_*`), and several
  library files are still named by origin (`retro_model`, `retro_poly`, `retro_gfx`,
  `vollmer_*`, `xsharp_*`, `bas_*`, `oldskewlish_*`). **This plan finishes U4 and U6**; it
  reverses those step-level name choices, not the decisions.
- **One program, one source file**; a card with several programs is a directory (12-28).
- **Pleasant duplicates stay** as variants or modes (12-28): this plan merges code, not cards.
- **U7: a dweet card shows the dweet**; its JS shortcuts stay on the dweet layer.
- **U15: `assets/` holds only embedded files**; code that decodes data lives in a library.
- **The record texts stay unshown** (01-01): `original_file`, `author`, `math_formula` and
  `description` are kept, though the cards show only number, name and summary.
- **Comments cite no documents** and stay true of today's code.

## 2. What the sweep found

### 2.1 Names that need outside knowledge

About 20 of the ~60 library files, and some 2000 tokens in the effects, carry a person's,
group's, program's or DOS unit's name where the concept would do. The families:

| Family | Whose | Examples (uses) |
|---|---|---|
| `retro_*` | Johan Gardhage's RETRO library | `retro_model` (~120), `retro_poly` (~100), `retro_320x240` (~70), `retro_gfx` (~65), `retro_below` (~40), `retro_deltatime` (~23), `retro_angles`, `retro_turn`, `retro_gradient`, `retro_color`, `retro_unit` |
| `oldskewlish_*` | Pierre-Jean Turpeau's sample framework | `oldskewlish_x86` (~52), `oldskewlish_color` (~43), `oldskewlish_milliseconds`, `oldskewlish_timeline`, `oldskewlish_gfx`, `oldskewlish_int_random`, `oldskewlish_float_random`, `oldskewlish_time_step`, `oldskewlish_circle_steps` |
| `u3d_*`, `u_vga`, `u_pal` | Bas van Gaalen's Pascal units | `u3d_angles`, `u3d_rotate`, `u3d_project`, `u3d_unit_tables`, … (~140); `quad_filler::u_vga()`; `bas_program`'s section banners `---- u_vga ----` |
| `bas_*` | Bas van Gaalen | `bas_program` (~118), `bas_logo` (~34), `bas_cube_faces`, `bas_cube`, `bas_hexagon`, `bas_l4a`, `bas_tmap_cube_*` (Jeroen Bouwens's cube, not Bas's) |
| `vollmer_*` | Daniel Vollmer | `vollmer_object`, `vollmer_spans`, `vollmer_program`, `vollmer_maps` (a file and a different struct of that name), … (~230) |
| `xsharp_*` | Michael Abrash's X-Sharp | ~30 prefixed names in three directories, all for one program (`spotlit_ball`) |
| person-named rules | Alois Zingl, Dahl | `zingl_line_pixels` (Bresenham, ties step both axes), `dahl_line_pixels` (a per-axis accumulator) |
| pictures | | `bas_logo` *(checked: the 102x32 word "Explorer", a smaller twin of `explorer_logo`'s 157x41)*, `kewlaard_picture` (AARDVARK's mascot), `gfxfx2_logo`, `gfxfx2_picture` (six tiles spelling GFX FX2), `slide_font` |
| effect files | | `paltest`, `xfade`, `scale`, `advisory`, `laber`, `effect4_stretcher`, `strscr_stretcher`, `explorer_stretch`, `second_reality_wormhole`, `gardhage_fire`, `trans_glass3d`, `polygoned_*` ("polygoned" is not English), RETRO's `flatcube` … `phongcube` beside Bas's `gouraud_shaded_cube` |
| dweets | | `u00` … `u26`, `uu16`: the sample's function names |

Names that also hide the lesson: `u3d_unit_tables`, `threedee_tables` and `wrapped_cos_tables`
are named after programs but each is a sign convention (sine and cosine negated; cosine
negated; a wrapped cosine), which is what a reader should learn. `retro_below(g, n)` can return
n *(checked)*. `quadratic_sprite` falls linearly *(checked)*. `retro_gradient`'s point is that it
stops a step short of its end. `oldskewlish_x86` is `mode_13h` with another start palette
*(checked)*: the BIOS colours as Turpeau's table holds them, a few entries off.

Local names in ports keep Pascal's abbreviations (`m_stab`, `m_ctab`, `xidx` that walks rows,
`hmap`, `lmap`, `k_ptab`, `txt`, `slen`, `m_magntab`, `nmax`, `w4`, …, about 80 members), and
some classes differ from their file (`dypp_scroller.cc` holds `dypp_effect`,
`chrome_polyhedra.cc` holds `environcube_effect`, `realtime_julia.cc` holds `julia_effect`,
`phosphor_lissajous.cc` holds `fadeplot_effect`, `shaded_balls.cc` holds `vectorballs_effect`,
`rotozoomer.cc` holds `rotozoom_effect` while `rotozoom_effect.cc` is the card). CamelCase types
remain in seven own effects (`Particle`, `VertexUV`, `Triangle`, `DeformType`, `PolyType`,
`DistortMode`, `SampleMethod`).

Names a reader can look up, and that are the technique's actual library or runtime, are fine:
`glibc_random`, `turbo_pascal`, `turbo_pascal_real`, `hoare_sort`, `dwitter_program`, and
X-Sharp as a library.

### 2.2 Same job, different code

Library level:

- **16.16 fixed point twice:** `fixed16` sits in `runtime/x86_conversion.hh`; raw-int functions
  and `fixed_vector`/`fixed_matrix` in `geometry/fixed_math.hh`; four conversions
  (`float_to_fp16` truncating, `xsharp_fixed` rounding, `to_fixed` = `fixed16::of`).
- **The 256-entry DAC palette spelled six ways** (`bas_program::palette`, a function
  `dac_palette()`, `optimal_palette::palette`, `unscaled()`, `xsharp_palette()`,
  `bas_logo::palette()`, 29 raw `std::array <dac_color, 256>`), while `palette` also names
  `oldskewlish_color::palette` (colours) and the engine's `neutrino::palette`.
- **Palette builders in three namespaces** (`oldskewlish_color`, `retro_gradient` in
  `palette.hh`, `retro_color`'s median cut): a reader looking for "a gradient" searches three
  files whose names do not say gradient. Gradients from segments are written three more ways
  in `gardhage_fire`, `firelogo`, `taller_fire` and `palette_fade_plasma`.
- **The neighbour-mean pass (fire blur) three ways:** `retro_gfx::mean_blur`,
  `pixel_passes::mean4_in_place`, and by hand in `convection_fire`.
- **Six projections and seven rotation families**, kept apart for exactness (right), but named
  by origin so a reader cannot find "the rotations" as a set.
- **Two clip helpers** (`gallery/pixels.hh` `clip`, `raster/pictures.cc` `clipped`); **three
  rectangle fills** with three corner conventions; **the glyph bit test twice**.
- **`retro_model`'s eleven `render_*` bodies** repeat one skeleton.
- **`bas_logo` is ~190 lines of hand-copied bytes**, where `explorer_logo` reads its Pascal
  constants from an asset through `pascal_bytes`; `pascal_bytes`, a general parser, lives in
  `bas_pictures.hh`.
- **The 6-bit palette file decoded by hand four times**, and `morphing_balls` parses its form
  files, ball bitmaps and palette inside the effect (against U15).

Effect level (own effects unless said):

- **Fixed-rate stepping rebuilt in ~15 own effects** *(checked: 14 files hold a
  `retrace_clock` member)*: a `retrace_clock m_frames{60}` and a `draw_frame()` loop inside
  `step()`, so `draw()` is empty and a reader looking at `draw()` finds nothing. `convection_fire`
  and `realtime_julia` roll their own accumulators.
- **Phosphor trails** (`attenuate_table` + remap, or `decay_table`) written in six effects.
- **Lit balls** (`shaded_balls`, `bouncing_spheres`): one light, one wrapper, twice.
- **Additive glass twice:** `glenz_vector` and `trans_glass3d` share the cube, the octahedron,
  the camera, the keys and the saturating-add spans; one sorts faces "so back-faces blend
  through" *(checked)*, the other says order does not matter, which is right for a clamped
  add of non-negative amounts.
- **Own meshes built by hand** in five effects (cube, octahedron, icosahedron); the unification
  plan's move of them into `geometry/meshes.hh` was not done.
- **Two tunnels** compute the same angle/depth lookup, one as a table, one per pixel per frame;
  **two wormholes** (`index_wormhole` on card 1, `bent_wormhole` on card 26) are one technique
  on two cards; **two voxel-space renderers** (`fractal_landscape`, `voxel`).
- **Backdrops:** `pixelate` and `mesh_distort` both draw a "NEUTRINO" title and a checker floor,
  by two different pieces of code; `texture_cube` and `uv_deformations` share a four-bank
  palette and a banked shade.
- **Smaller:** clamped displaced sampling (4), clipped blended lines (2), brightness to entries
  1..255 (6), pressed +/- by hand (4), shade banks (2), two coordinate hashes, two own sine
  tables where `fill_sine_table` fits, own clocks in `line_dance` and `lens`, an own xorshift in
  `fractal_landscape`, hand screen clears that equal `frame_start::clear` (ports: 3; own: 2).
- **Ports:** the copper trio repeats its setup; PLASMA1 and PLASMA share one `frame()` but for
  rows, columns and a step; one Turbo Pascal sine palette is written two ways
  (`checker_plasma`, `mode_q_plasma`); Bas's quad fill is spelled out in seven solids;
  `object_mesh` is defined twice; Bas's writetxt is written twice; the STARS palette and masks
  are in both `starry_sky` and `twinkling_constellations`.

### 2.3 Docs that hide or misstate the technique

- **The own-effect template:** 45 files open with a "Demonstrates:" list *(checked)*, much of it
  API names ("via euler::quaternion<float>") and adjectives. "Authentic" appears 43 times
  *(checked)*; hype words (cyber, synthwave, psychedelic, hypnotic, iconic, blinding, ethereal,
  high-performance, …) 102 lines *(checked)*.
- **Port diaries:** in ~40 port docs the technique is mixed with fidelity notes (Reals as
  doubles, Randomize at 12:00, BIOS key repeat, allocator zeroing, which compilers' long double).
  The sentence "The program ran until a key …; here it runs until the card is left" is in 29
  files; "ran as fast as it could; here a pass takes a retrace" in 5.
- **Own effects wearing a port's label:** ~20 own effects say "Reconstruction of X.PAS" or start
  their description with a program's name, and their cards give `original_file` and `author` as
  if ported. Three cards already use the right form: `.original_file = "the gallery's own, after
  …"` (`fractal_plasma`, `line_art`, `snow`).
- **Spec dumps:** `fractal_plasma` and `line_art` bury their technique under 27 lines of
  parameters.

### 2.4 Structure that distracts

- **Modes as ints with a legend comment** (~50 members, `int m_mode = 0; // 0 = …`) where
  `uv_deformations` already shows `enum class` with `cycle`.
- **Scenery outweighs the technique:** `water_reflection` has ~100 lines of skylines and ~20 of
  reflection; `pixelate` (533 lines) has its filter in 48; `mesh_distort` likewise.
- **`mask_effect`'s ~60 lines of key latches**, the only latch in the tree.
- **Magic numbers:** 24 literal `160.0f, 100.0f` centres, `0xfe00`, `64000/320/199/319` in
  `vollmer_spans.cc`.
- **Noise:** 39 `static_cast <std::uint8_t>` on an `int` palette index; `// ----` banners;
  numbered step comments.
- **Dead code:** positions set then overwritten before the first draw (`field_lines`,
  `liquid_metaballs`), double initialisations (`bump`, `metallic_copper`, `chrome_polyhedra`), an
  always-0 `m_start` (`trail_stars`), two dead mesh definitions kept for a test.
- **Libraries:** `screen.cc` opens with a 54-line palette table; `raster/pictures.hh` sits
  beside the `pictures/` directory and means something else.

### 2.5 Defects (wrong docs and names)

Checked:

- `screen/retrace_clock.hh:11,18`: "70 a second in mode 13h, Mode X and the text modes"; Mode X
  is 60 (`display.hh`).
- `dot_flag/waving_flag.cc:36`: "4,000-node … lattice mesh simulating cloth aerodynamics"; the
  code is a closed-form wave. Its `struct Particle` is a dot of the cloth.
- `xor_patterns`: "Sierpinski Fractal Carpet" is `(x ^ y) & 0xFF`, the XOR texture; "Bitwise
  Automata Mandala" is no automaton. `moire.cc:64` says "Sierpinski Lattice" too.
- `moire.cc:38`: "high-performance Mode 13h inner loop"; it is a canvas effect.
- `trans_glass3d.cc:50`: "specular shine"; the shading is diffuse plus an edge term.
- `water_effect.cc:39-40`: "Snell's law … ray-bending", "caustic light refraction".
- `glenz_vector.cc:276`: the sort "so back-faces blend through" does nothing for a clamped add.

Checked in step 0, all true: `multi_wave_plasma`'s colours run lime, red, violet, cyan, not
"red, gold, cyan, violet"; `wavy_ribbon`'s "Fourier decomposition" and "3D silk" are three sines
drawn apart and a gradient column; `sinmap` has no mesh; `spiral_twister`'s "Gouraud" is a
normal interpolated and lit per pixel, Phong shading; `second_reality_wormhole`'s 1.15 is not
the 6:5 its comment's 5:6 pixels ask, and the gallery shows square pixels anyway, so the
comment now says what the factor does and the look stays; `glenz_vector`'s `StarOctangula` is a
cube with a pyramid on each face, flat enough to be a rhombic dodecahedron (its name is step 3's).

Done in step 0: each of these docs and texts says what its code does; `glenz_vector` draws its
faces unsorted, which gives the same pixels, as a saturating add of colours gives one sum in
any order.

Not a defect: the review of card 35 said `multi_sprites`' formation 0 speeds up with the frame
rate. It does not: the engine updates effects at a fixed 120 ticks a second.

## 3. Target shape

### 3.1 The rule for names

A thing is named for what it is or does. Its origin goes in the first line of its doc comment
("RETRO's RETRO_CLAMP", "u_3d's rotate"). A name keeps its source only where the source is a
library a reader can look up and is the technique: X-Sharp becomes one `xsharp::` namespace with
plain names inside; `glibc_random`, `turbo_pascal`, `turbo_pascal_real` stay. Files and classes
share a name. Enums are `enum class`, snake_case.

### 3.2 The name catalogue

Libraries (built in step 2):

| Now | Proposed | What it is |
|---|---|---|
| `retro_320x240` | `window_320x240` | a 60 Hz 320x240 window at 4:3, starting black |
| `oldskewlish_x` | `window_320x200` | a 60 Hz 320x200 window |
| `oldskewlish_x86`, `start_palette::oldskewlish` | `mode_13h_framework_palette`, `start_palette::framework` | mode 13h with the framework's near-BIOS start palette |
| `retro_deltatime` | `seconds_since_last_frame` | |
| `oldskewlish_milliseconds` | `milliseconds_since_start` | |
| `oldskewlish_time_step` | `milliseconds_since_last_frame` | |
| `retro_unit` | `random_unit` | rand() / RAND_MAX, 0 to 1 |
| `retro_below` (int, float) | `random_scaled` | (int) (unit · n): 0 to n |
| `oldskewlish_int_random`, `oldskewlish_float_random` | `random_between` (int, float) | |
| `2147483647` ×3 | `glibc_random::max` | RAND_MAX |
| `bas_program` | `pascal_program` | a Turbo Pascal program run a retrace at a time, with the units' routines |
| `vollmer_program` | `mapped_object_program` | |
| `retro_model` | `obj_model` | an OBJ model turned, projected and drawn |
| `retro_angles`, `retro_turn` | `radian_angles`, `axis_turns` | |
| `retro_model` members `c`, `cintensity`, `facenormal`, `shadetable`, `texmap`, `envmap` | `base_color`, `shade_count`, `face_normal`, `shade_table`, `texture`, `environment_map` | |
| `retro_poly` | `polygon_fills` | the scanline fills, flat to Gouraud-textured |
| `retro_gfx` | split: its lines to `raster/lines`, `mean_blur` and the taps to `raster/fire_blur` | |
| `u3d.hh`, `u3d_*` | `byte_angle_3d.hh`: `byte_angles`, `rotate_by_tables`, `project_by_tables`, … | integer 3D on 256-step angles |
| `u3d_unit_tables`, `threedee_tables`, `wrapped_cos_tables` | `negated_trig_tables`, `negated_cosine_tables`, `wrapped_cosine_tables` | the sign conventions |
| `vollmer_object`, `read_vollmer_object` | `fixed_point_object`, `read_666_object` | |
| `vollmer_spans`, `vollmer_maps` (struct) | `mapped_span_filler`, `span_maps` | spans mapped over a depth buffer |
| `pictures/vollmer_maps` | `pictures/texture_maps` | |
| `xsharp_*` (~30) | `xsharp::*`, plain names | |
| `zingl_line_*`, `dahl_line_*` | `bresenham_line_*`, `accumulator_line_*` | |
| `oldskewlish_circle_steps` | `bresenham_circle_steps` | |
| `oldskewlish_gfx` | into `raster/circles`: `fill_circle`, `add_circle`, `draw_circle_outline`; `quadratic_sprite` → `radial_sprite` | |
| `oldskewlish_timeline` | `millisecond_timeline` | |
| `quad_filler::u_vga()` | `quad_filler::inset_by_one()` | rows 1..199, columns 1..319 |
| `oldskewlish_color` | into `screen/palette.hh`: `hex_color`, `lerp_truncated`, `lit_gradient`, `cosine_gradient`, `linear_gradient`, `fade_palettes`, `fade_palettes_over_time` | |
| `retro_gradient` | `truncated_gradient` | stops a step short of its end |
| `retro_color` | `median_cut`: `median_cut_palette`, `shade_table` | |
| `fixed16` + `fixed_math` | one `geometry/fixed16.hh`; `to_fixed_truncated`, `to_fixed_rounded` | |
| `std::array <dac_color, 256>` ×6 spellings | `dac_palette`; the function `dac_palette(colors)` → `to_dac_colors` | |
| `bas_cube`, `bas_hexagon`, `bas_l4a`, `bas_cube_faces`, `bas_tmap_cube_*` | by shape: `cube_60`, `hexagon_ring`, `letters_l4a`, `cube_faces`, `triangle_cube` | |
| `bas_logo` | `explorer_logo_small` (and `explorer_logo` stays) | the word "Explorer", 102x32 |
| `kewlaard_picture` | `aardvark_picture` | |
| `gfxfx2_logo`, `gfxfx2_picture` | `gfx_fx2_logo`, `gfx_fx2_tiles` | |
| `pascal_bytes` in `bas_pictures.hh` | `pictures/pascal_constants.hh` | |
| `raster/pictures.hh` | `raster/draw_picture.hh` | |

As built in step 2, where the names differ from the table or it left them open:

- `oldskewlish_x86` is `mode_13h_framework`, the display; its start palette is
  `start_palette::framework`.
- `retro_gfx`: `draw_point_wrapped` and `draw_line` went to `raster/lines`, with
  `check_screen_buffer`, which both files use; `draw_fire_line`, `blur_edges`, `blur_tap`,
  `blur_4_taps`, `blur_8_taps`, `mean_blur` and `flare_bottom` went to `raster/fire_blur`.
- `oldskewlish_color`: its `palette` is `palette_colors`, `to_color` is `hex_color`, `int_lerp` is
  `lerp_truncated`, `lighting_gradient` is `lit_gradient`, `trigonometric_gradient` is
  `cosine_gradient`, `fade_palette_lerp` is `fade_palettes` and `fade_palette_time` is
  `fade_palettes_over_time`.
- `retro_color`: `unscaled` is `unscaled_dac_colors`, `optimal_palette` is `median_cut_palette`,
  `make_optimal_palette` is `make_median_cut_palette`.
- `u3d`: `u3d_one` is `trig_table_one`, `u3d_eye_distance` is `eye_distance`, the tables are
  `trig_table`, `trig_tables`, `sine_table_128` and `cosine_table_128`, `wrapped_cos` is
  `wrapped_cosine`, `u3d_rotate_real` is `rotate_in_reals`, `u3d_project` is
  `perspective_project`, `u3d_tmap_corner` and `u3d_tmap_project` are `shaded_corner` and
  `project_shaded_corner`, and `u3d_faces_front` is `faces_front`.
- Vollmer's engine: `vollmer_point`, `vollmer_face`, `vollmer_view` and `vollmer_cube` are
  `fixed_point_corner`, `fixed_point_face`, `fixed_point_view` and `fixed_point_cube`;
  `vollmer_angle` and `vollmer_turn` are `sine_cosine_512ths` and `turn_by_512ths`; the span
  filler's parts are `span_columns`, `span_fill_params` and `span_shade_table`; the map readers are
  `read_texture_4096` and `read_environment_128x256`.
- `bas_tmap_cube_*` is `triangulated_cube_20_*`, `bas_pictures` is `pictures/gfx_fx2_pictures`.
- X-Sharp's names are in `demoscene::xsharp`, the files still `xsharp_*`; `xsharp_fixed` is
  `xsharp::to_fixed` and `xsharp_page` is `xsharp::page_size`. A member named as its type is
  declared with the namespace (`xsharp::mesh mesh`).
- `float_to_fp16` is `to_fixed16`. The truncating and rounding pair (`to_fixed16`,
  `xsharp::to_fixed`) is left to step 4, one function per job. X-Sharp's INT_TO_FIXED, local to
  its polygons, is `int_to_fixed`, so that no argument's type picks between it and
  `xsharp::to_fixed`.
- RETRO's colours: the model's `c` is `base_color`, a face's `c` is `added_color`, a
  `polygon_point`'s `c` is `color` and a `light_point`'s is `base_color`. The fills lost
  RETRO's abbreviations with the model: `draw_texmap_polygon` is `draw_textured_polygon`,
  `draw_texmap_envmap_bump_polygon` is `draw_textured_environment_bump_polygon`, and so on.
  Two are easy to confuse: `draw_textured_shaded_polygon` (RETRO_DrawTexMapGouraudPolygon)
  looks each texel and its shade up in the shade table, while `draw_gouraud_textured_polygon`,
  the gallery's own fill after u_vga's gouraudtexture, adds the colour to the texel.
- `glibc_random::max` is RAND_MAX; the 2^31 - 1 in the seeding is glibc's modulus and stays.
- `random_between`'s two overloads are picked by the arguments' types, so the callers of the
  float one that passed ints now pass floats.
- The test suites are named after their files.

Effects (file = class), proposed: `paltest` → `fade_and_cycle`, `xfade` → `cross_fade`, `scale` →
`scaled_picture`, `advisory` → `text_mode_plasma`, `laber` → `smeared_rotozoom`,
`effect4_stretcher` → `accordion_stretch`, `strscr_stretcher` → `wobble_stretch_scroller`,
`explorer_stretch` → `sine_row_stretch`, `second_reality_wormhole` → `ring_wormhole`,
`gardhage_fire` → `blurred_fire`, `sinmap` → `sine_warp`, `mesh_distort` → `image_warp`,
`polygoned_*` → `filled_*`, `glenzcube` → `glenz_cube`, `glenzshadedcube` →
`shaded_glenz_cube`; RETRO's cubes get the technique in their names beside Bas's. Dweets by
their picture (`pong`, `fireworks`, …), the sample's `u10` kept in the doc line. The original
program's name stays as the first word of each description.

As built in step 3, where the names differ from the proposal or it left them open:

- `gardhage_fire` is `eight_neighbour_fire`: every fire blurs, and this one averages the eight
  neighbours. `sinmap_effect` and `mesh_distort_effect` are `sine_warp_effect` and
  `image_warp_effect`, as the flat `effects/` files keep `_effect`.
- Bas's solids lit by depth are `depth_shaded_cube`, `depth_shaded_hexagon` and
  `depth_shaded_objects`; `polygoned_cube` and `polygoned_l4a` are `filled_cube` and
  `filled_letters`. Jeroen Bouwens's `gouraud_shaded_cube`, Gouraud by depth, is
  `depth_gouraud_cube`, so that RETRO's `gouraudcube` takes `gouraud_shaded_cube`.
- RETRO's cubes are `hidden_line_cube`, `flat_colored_cube`, `flat_shaded_cube`,
  `phong_shaded_cube`, `glenz_cube`, `shaded_glenz_cube`, `plasma_textured_cube` and
  `scroll_textured_cube`; `firecube` and `firelogo` are `burning_wireframe` and `burning_text`;
  `trans_glass3d` is `lit_glass`. Their sample names stay where they name the programs: the
  descriptions, the tests, the README and `assets/ASSET_SOURCE.txt`.
- `advisory`'s parts are `half_block_plasma` and `sine_steered_starfield`; the harmonic
  stretcher's factory is `make_harmonic_wobble_stretch_scroller`.
- Outside the proposal: `chartest_scroller` and `oldy_scroller` are `rom_font_block_scroller`
  and `block_font_scroller`, TEXTURE's `texture_screen` is `shrinking_rotozoom`.
  `thedraw_scroller` keeps its name: TheDraw is a format a reader can look up, as PCX is.
- The classes named apart from their files take the file's name (`chaos_zoom_effect` is
  `chaos_zoom`, `vectorballs_effect` is `shaded_balls`, and ten more).
- A dweet's file, class and factory are its picture (`pong.cc`, `pong`, `make_pong`); each
  description still starts "dwitter uNN".
- Types and modes: the CamelCase types are snake_case (`cloth_dot`, `textured_vertex`, `face`,
  `solid_mesh`), the modes `enum class` with named values (`glenz_vector::solid`,
  `uv_deformations_effect::deformation`, `image_warp_effect::warp`, `pixelate_effect::mode` and
  `sample`, `dotmorph_effect::shape`, `styled_metaballs::style`). `glenz_vector`'s third solid,
  a cube with a pyramid on each face, is `rhombic_dodecahedron`: its pyramids' tips sit at twice
  the cube's half side, so each two triangles across a cube edge are one rhombus.
- Palettes are named by their colours (`neon_cyan` is `cyan`, `cyberpunk` `magenta`,
  `liquid_chrome` `pale_blue`, …), the library's ramps `sunset_flame` and `solar_gold` are
  `red_gold_ramp` and `pale_gold_ramp`; the starfield's hyperdrive is a boost, "H: Boost".
- Abbreviations are spelled out file by file (`m_stab` is `m_tops`, `stab1` and `stab2` are
  `sine_table` and `cosine_table`, `m_i1` and `m_j1` are `m_x_phase` and `m_y_phase`, `xp` and
  `yp` are `screen_x` and `screen_y`, `m_rom` is `m_font`, RETRO's `deltatime` is `seconds`, …).
  Kept where a doc's formula uses the same letters, so code and formula read alike: `s1` and
  `s2` in `dot_chain`, `f` in `styled_metaballs`, `d` and `s` in `index_wormhole`, `j` to `j5`
  in `text_mode_plasma`; single-letter loop variables stay. A name says what the value holds:
  `dragonball`'s `dist` is `m_focal_length`, the ring sizes are half-axes, the z bounds are
  `lowest_z` and `highest_z`, and the shaded solids that used u_3d's 200 use the library's
  `eye_distance` instead of a copy of their own.
- The own effects' hints name the effect, not a program ("(the cylinder tunnel)", "(the
  gallery's own)").
- Cards say what they show: #1 is "Wormhole" (the README names Second Reality), #2 "Voxel
  Space" (the README names NovaLogic's Comanche), #8 "Fire", #12 "Sine Warp" and #46 "Image
  Warp".
- `sine_warp_effect` works out its vertical amplitude, three quarters of the horizontal, where it
  uses it. The stored 14 is gone: it held before the first update and for the frame after each
  R, where the others used 13.5; those frames change, as an own effect's may (U5).
- `flare_bottom`'s `chaos` is `one_in`.

### 3.3 A program's source

1. `@brief`: the technique in one sentence.
2. **How it works**: the algorithm in a short paragraph, formulas where they help.
3. Last, **Port notes** for a port (the quirks kept for exact frames), or **After** for an own
   effect ("the gallery's own, after the idea of FIELD.PAS; not a translation").
4. What every port of a family does (runs until the card is left, a pass a retrace, the key
   buffer) is said once, in the base's doc, and not repeated.

No API names, adjectives or verification history in docs; those go to the line they explain or
to the test.

### 3.4 One function per job

The duplicates of §2.2 become one function each, in the library their concept names:
`gallery/pixels.hh` gets `fade_trails`, `sample_clamped`, `for_each_line_pixel`, `plot_dot`;
`gallery/themes.hh` gets `intensity_entry`, `shade_banks`; `gallery/surfaces.hh` `shade_ball`;
`geometry/meshes.hh` the own meshes; `gallery/keys.hh` `pressed_plus_minus`. Port duplicates
merge only where the arithmetic is the same (frames exact); the rest are cross-referenced in
their docs so a reader sees they are one idea.

As built (step 4):

- **Pixels** (`gallery/pixels.hh`): `sample_clamped` (seven effects, chaos_zoom's port among
  them), `plot_dot` (six, index_wormhole's port among them), `for_each_line_pixel` (line_dance,
  glenz_vector), `fill_column` (the two voxel renderers' spans); one `clip_run`
  (`raster/pixel_passes.hh`) for the gallery's clip and `draw_picture`'s. No `fade_trails`:
  `remap_indices` with `attenuate_table` or `decay_table` is already the one function the trail
  effects call. `fill_sine_table` for wavy_ribbon's, wobble_stretch's, field_lines' and moire's
  own tables.
- **Palettes and shading:** `set_palette_banks` (the plan's `shade_banks`, named as the
  `set_palette_*` family), `shade_in_bank` and `intensity_entry` in `gallery/themes.hh`;
  `shade_ball` in `gallery/surfaces.hh`; `read_dac_palette` (`screen/display.hh`) and
  `read_vga_palette` (`pictures/picture.hh`) for the four 6-bit palette files;
  `table_plasma::three_sine_palette` for PLASMAT and GFXFX2's PLASMA2;
  `blinking_stars/star_bands.hh` for STARS' crosses and bands, which the twinkling
  constellations share.
- **Geometry:** `obj_model`'s renders share `for_each_face_far_to_near` and `draw_face_edges`,
  each shade formula staying in its render, where it is the lesson; `quad_filler::fill_face` for
  the seven solids; `cube_40_points` in `geometry/meshes.hh`; `fixed16::of` for the three
  int-to-16.16 conversions, X-Sharp's keeping its INT_TO_FIXED name over it; the own effects'
  cube, octahedron and hexagonal ring as float meshes in `geometry/meshes.hh`, each effect
  keeping its own caps, and chrome_polyhedra its cube's triangles; one `object_mesh` for the two
  programs built with one of several objects.
- **The rest:** `glyph_bit` (`text/rom_glyphs.hh`); `random_below`, and `random_between` through
  `random_unit`; `table_plasma::draw_table_plasma` for PLASMA1 and PLASMA; `frame_start::clear`
  in four ports that cleared by hand; `count_after_plus_minus` (`gallery/keys.hh`), the plan's
  `pressed_plus_minus` made to return the count, so each effect's limits read as named fields;
  `word_at` and `signed_word_at` (`runtime/x86_conversion.hh`) for the files' 16-bit numbers;
  VECTBALL's readers in `pictures/vectball_files`; `coordinate_hash` (`gallery/surfaces.hh`),
  the floor's, which pixelate's stars now use; `neutrino::random_generator` in place of
  fractal_landscape's own xorshift.
- **Cross-referenced, not merged**, their arithmetic differing: `to_fixed16` (truncates) and
  X-Sharp's `to_fixed` (adds 0.5), so §3.2's `to_fixed_truncated` and `to_fixed_rounded` are
  dropped; RETRO's `mean_blur` and the fires' `mean4_in_place`; X-Sharp's `fill_rectangle` and
  Bas's `draw_rect_fill` (their corners); the two wormholes, the two tunnels and the two voxel
  renderers; hidden_lines' cube and `cube_60` (its faces wind one way, for its facing test).
- **Looked at and left:** rubber_vector's edge steps (its own, told in its port notes), BURN's
  `fast_random` and ADVISORY's generator (two algorithms), convection_fire's blur (its taps
  shifted by a wind), the copper trio's one-line place loop. The text stamps move with the backdrops (step
  6); the own effects' clears and clocks with their clock (step 5).

### 3.5 The own effects' clock

`canvas_effect` takes an optional fixed rate and calls a `frame()` hook that many times a second,
as `screen_effect::frame()` does for the ports. The 16 hand-rolled loops, accumulators and
empty `draw()`s go.

As built (step 5):

- **The clock:** `canvas_effect(frame_rate{n})` calls `frame()` n times a second after `step()`,
  on the ports' `retrace_clock`, catching up 8 at most; `reset_time()` starts those frames again
  as a fresh effect's, as the accumulators' resets did; `draw()` is no longer pure, so an effect
  that draws in `frame()` leaves it. On it: at 60, `attractors`, `dotmorph`, `dots_wave`,
  `line_dance`, `phosphor_lissajous`, `radar_sweep`, `water`, `wavy_ribbon` (its phases' step
  now inside `frame()`) and `convection_fire` (its accumulator); at 70, `feedback_zoom`,
  `fractal_plasma` (the palette it shows now set in `frame()`), `line_art`, `qix` and `snow`; at
  50, `realtime_julia`'s palette turn (its accumulator); at 25, `plasma_tunnel`'s colour turn.
  `line_dance`'s own double clock is the base's `time()`, doubled. What these effects counted as
  steps they now call frames (`fractal_plasma`'s `rest_frames` and the like, `m_frame` in
  `feedback_zoom`, `snow` and `qix`), and `fractal_plasma`'s square round the disc is its border.
  Tested in `tests/lib/test_canvas_effect.cc`.
- **Left, with reasons:** `lens`'s bounce phases, which stop while the arrows steer the lens, as
  the base's clock does not; the 18 own effects' `canvas().clear(0)`, kept in `draw()`, with no
  clearing option in the base, since the visible clear says the frame starts from black.
- **Modes as enums:** an `enum class` named for what it chooses (`look`, `theme`, `shape`,
  `pattern`, `curve`, …), ending in `count` for `cycle`, as `uv_deformations`' `deformation` did; a
  switch over one handles `count` in its `default:`, or, with none, in `case …::count: break;` as
  `fractal_plasma`'s did. In `attractors`, `bouncing_sphere3d`, `bump`, `checkerboard3d`,
  `chrome_polyhedra`, `convection_fire`, `dots_wave`, `field_lines`, `gravitational_well`,
  `line_dance`, `lit_glass`, `liquid_metaballs`, `moire`, `multi_sprites`, `phosphor_lissajous`,
  `rotate3d`, `rotozoomer`, `shaded_balls`, `sine_warp`, `snow`, `spiral_twister`,
  `water_reflection`, `wavy_ribbon`, `xor_patterns`, and the ports `outlined_twister`,
  `particle_flows`, `palette_fade_plasma` and `raycast_tunnel`; the themes switched on numbers
  likewise (`bouncing_sphere3d`, `checkerboard3d`, `dot_tunnel`, `dotmorph`, `feedback_zoom`,
  `glenz_vector`, `gravitational_well`, `line_dance`, `metallic_copper`, `moire`, `multi_sprites`,
  `qix`, `twinkling_constellations`, `water_reflection`, `wavy_ribbon`, `xor_patterns`);
  `twinkling_constellations`' two sky modes are a `bool`. The comments that only repeated a value's
  name went. Left: the themes that index a table of gradients, the table naming them
  (`chrome_polyhedra`'s also picks its environment by that index, `spiral_twister`'s treats the
  first one apart); `rototunnel`'s pattern, passed on to `tunnel_texture::make`, which numbers its
  textures; `trail_stars`' draw type, whose wrap keeps the trails for one frame, as the original's
  does; `image_warp`'s and `pixelate`'s scenes, for step 6.
- **Magic numbers:** `screen_centre` in `screen/display.hh` for 19 of the 24 literal
  `160.0f, 100.0f` (`liquid_metaballs`' 5 went as dead code); `mapped_span_filler`'s sizes from
  the screen's; `credits_roll`'s `0xfe00`, SCR_UP's offset of the second last row, as that
  row's offset.
- **Dead code:** the first maps, shapes and textures of `bump`, `chrome_polyhedra`, `lit_glass`,
  `rotozoomer` and `shaded_balls`, made again by `reset()`; `field_lines`' and `liquid_metaballs`'
  first positions, overwritten by `step()`: they are placed on their paths in `reset()` and at the
  end of `step()`, so R shows the paths' start at once, not one frame of the old positions, and a
  picture drawn before the first update is the same as after it (tested); `trail_stars`' always-0
  `m_start`; `triangulated_cube_20`, which only a test read: its two programs read it now.
- **Noise:** `pascal_program`'s `// ---- u_vga ----` banners and the gallery's numbered render
  steps are plain comments. Left: the `static_cast <std::uint8_t>` on palette indices (the
  canvas takes a byte, and the cast marks where an int becomes one); `metallic_copper`'s
  members' defaults repeated by `reset()`, as every effect's are; `mask_effect`'s keys, already a
  table.

## 4. Decisions for the user

| # | Question | Options | Recommendation |
|---|---|---|---|
| R1 | The naming rule | (a) concept names; the origin in the doc's first line; only libraries a reader can look up keep their name (X-Sharp as `xsharp::`, glibc's rand, Turbo Pascal); (b) concept names for everything, X-Sharp too; (c) keep the family prefixes and fix only the worst | **Decided: (a)** (the user, 01-01): it finishes U4/U6, and where the source is a real library, its name is worth knowing |
| R2 | The catalogue (§3.2) | (a) as proposed, amended in one review pass; (b) name by name, per step | **Decided: (a)**, with R1: one pass keeps the names consistent with each other |
| R3 | The doc layout (§3.3) | (a) brief, how it works, port notes/after; (b) strip the marketing only | **Decided: (a)** (the user, 01-01): it puts the lesson first in every program |
| R4 | The own effects' clock (§3.5) | (a) `canvas_effect` with a rate and `frame()`; (b) keep the loops, rename `retrace_clock` for them | **Decided: (a)** (the user, 01-01): the technique then sits where a reader looks for it |
| R5 | Scenery in `water_reflection`, `pixelate`, `mesh_distort` | (a) move the backdrops into a `gallery/backdrops` library, frames unchanged; (b) filter pictures the gallery already has, frames change; (c) leave | **Decided: (a)** (the user, 01-01): the effect's file then shows only the filter; the look stays |
| R6 | Own effects that re-tell a port or each other on one card (`second_reality_wormhole` and WORMHOL1, `spiral_twister` and the outlined twister, `glenz_vector` and `trans_glass3d`, the two tunnels) | (a) keep them, share their code, and say in each what it adds; (b) drop the ones that add nothing | **(a)**, as pleasant duplicates stay (12-28); not asked again |
| R7 | The dweets' names | (a) by picture, the sample's name in the doc; (b) keep `u00` … | **Decided: (a)**, with R1: the status bar shows the file name |

## 5. Steps

Each step: Release-flags compile, a fresh review, the debug suite and mutations, the full suite,
a local commit. Ports' hashes never change; own effects' are re-pinned after a look (U5).

0. **Defects** (§2.5), their own commit.
1. **Docs** (§3.3): the layout, the own effects' labels and cards, the family sentences into the
   bases. Comments only. Done: every program's doc, the README's Technique lines; a second
   review found 15 explanations and 7 formulas untrue of the code, fixed before the commit.
2. **Library names and homes** (§3.2, libraries): file moves and renames, family by family.
   Mechanical; the frames prove them. Done; the names as built are listed under §3.2's table.
3. **Effect names** (§3.2, effects): files, classes, enums, Pascal abbreviations, dweets. Done;
   the names as built are listed under §3.2's effects.
4. **One function per job** (§3.4), frame-exact ones first. Done; what merged, what is
   cross-referenced instead and what was left are listed under §3.4. Every port's frames are
   unchanged; of the own effects', wavy_ribbon's second wave, moire's sine table, pixelate's
   stars and fractal_landscape's terrain changed. The new helpers have their own tests.
5. **The own effects' clock** (§3.5), modes as enums, magic numbers, dead code. Done; what was
   built and what was left is listed under §3.5.
6. **Backdrops** (R5). Done, every frame unchanged. As built:
   - `gallery/backdrops/`, a source each: `skylines` (`draw_skyline`, water_reflection's three
     skylines), `mosaic_scenes` (pixelate's four scenes, redrawn each frame, and
     `set_mosaic_palette`) and `warp_pictures` (image_warp's three pictures, and
     `set_warp_palette`). The two classes own the font and the title masks; a picture of the
     wrong size is refused. The palettes moved with the scenes they colour; water_reflection's
     stays, its darker half being the reflection's technique. The skylines are named for what
     they show; the other two sets share nothing but the effect that shows them, so they are
     named for it. The skylines' clear went: each sky covers its whole picture.
   - The scene ints became `mosaic_scene` and `warp_picture`, cycled by `cycle`.
   - The three hand-written text stamps (image_warp's `put_text`, pixelate's `put_block`,
     multi_sprites' `write_text`) are one `stamp_mask` in `pixels.hh`: a mask's set pixels, each
     a scale by scale block in its row's colour, its arguments in `stamp`'s order (grid,
     position, shape); a scale below 1 is refused. multi_sprites' backdrop stays in the effect:
     it is short, and its bits are the lesson (the sprites OR into them).
   - The two "NEUTRINO" titles and checker floors of §2.2 (pixelate's and image_warp's) now sit
     side by side and share `stamp_mask`, `floor_uv` and `checker`; they stay two pictures, as
     they differ in look (a 1x mask at scale 3 in a grey ramp over its shadow against a 3x mask
     in one colour; a fogged, scrolling floor under a ball against a still two-tone one).
   - Tested: `stamp_mask`, and each backdrop pinned by a hash, drawn whole and refusing the wrong
     size. The recorder and a probe pressing the keys that change the pictures (Space, Right, M,
     B) gave the same frames as before.

Steps 2 and 3 touch about 2000 tokens in ~200 files; the rest are small.

## 6. Not in this plan

- `to_cp437`'s hand-rolled UTF-8 decoder: a candidate engine capability (UTF-8 to CP437), to be
  raised on its own.
- The restart-on-R handlers (61): step 1 of the unification plan chose per-effect `keys()`;
  left.
- The RETRO cubes' `deltatime → advance → rotate → project → render` lines: they are the lesson
  of each program, and stay.
