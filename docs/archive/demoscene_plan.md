# Demoscene gallery: completeness plan

Status: **agreed**, 2026-12-28. The user answered every question (§11). Every milestone, M0
to M8, is done (2026-12-29).

Since 2026-12-30 the code is laid out by concept, as `docs/archive/demoscene_unification_plan.md`
describes and the gallery's README (§5, "How a Port Is Written") shows. The names below are
those of the time: the bases `mode13h_program`, `retro_program` and `oldskewlish_program` are
`screen_effect` on a display (`mode_13h`, `retro_320x240`, `oldskewlish_x86`, ...);
`effects/variants_effect.hh` is `gallery/variants_effect.hh`; `bas_3d` went into
`geometry/u3d` and `raster/`; `retro_random` is `runtime/glibc_random`; `retro_gfx` is in
`raster/`; and `oldskewlish_gfx` is split into `raster/oldskewlish_gfx`,
`screen/oldskewlish_color` and `runtime/oldskewlish_timeline`.

The gallery (`demos/demoscene`) had 48 cards when this plan was written; it has 58 now, every
milestone done. This
plan covers every source in the three collections it ports, and says for each one whether it
becomes a new card, a mode of an existing card, or nothing (and why). "Complete" means: every
source that shows something visually distinct is on a card, credited honestly, and every skipped
source has a stated reason.

## 1. What is decided and what is open

**Decided by the user, 2026-12-28:**
- **Card 48.** The text-mode scrollers draw on `demoscene::text_mode_canvas` (demos only, 640x400,
  VGA register names), with End Horizontal Blanking, the text cursor and the hardware split
  screen (d46d13b, d1f7741, 04730a7).
- **Pleasant duplicates are kept.** A variant of an effect already in the gallery (another
  starfield, plasma, fire, ...) joins that card as a mode, not skipped. Only tools, tests, broken
  sources and unfinished games are skipped.
- **Original bugs** are written as intended, and listed as deviations in the port.
- **One source program, one source file.** When a card shows effects from several programs (plasma1,
  plasma2, plasma3, ...), it gets a directory, `effects/plasma/`, with each program's effect in a
  source of its own. One file holding them all is hard to follow (§3).
- **Answers to the first round** (§11 has them in full):
  - Bas's public-domain pictures are embedded.
  - The MIT notices get a file.
  - The Gouraud fill stays in the demo.
  - Hidden-line removal goes on Shaded Solids.
  - TSTSCR is skipped.
  - The dwitter one-liners are ported, with a note.
  - New cards continue from 49.
  - The mask model and its texture maps are used, with a note.
  - MINIGAME is not needed.
  - A card with several programs' effects holds them in a shared `variants_effect` (§3).
- **#49, decided 2026-12-28:** its 13 programs are 13 variants on Space, each a faithful port in
  a source of its own, Bas's first, then Gardhage's; a program's own options (3D_13H's nine
  meshes, 3D_LINE's two) on another key. The shading-by-mesh grid sketched first is dropped.
  I2 stays one shared Gouraud fill in the demo, used by every Gouraud program; a port matches
  its original only where the fills agree.
- **I2 follows RETRO's fill, decided 2026-12-28:** `RETRO_DrawGouraudPolygon` (any polygon, float
  edges through RETRO's edge scanner, half-open rows and spans, the colour truncated per pixel),
  over u_vga's `gouraud` (integer Bresenham triangles, inclusive spans, a row past the lowest
  corner). gouraudcube and maskdemo match their originals; 3D_TMAP1 does not, and its test checks
  the port's own frames. u_vga's routine was decoded and matched all 256 of 3D_TMAP1's frames
  before the choice.

## 2. Sources and where they stand

| Collection | Path | Licence | Sources | Ported before card 48 | Not ported |
|---|---|---|---|---|---|
| Bas van Gaalen, GFXFX2 | `/home/igor/games/bas` | public domain | 173 `.PAS` | 36 | 137 |
| Johan Gardhage, retro-demoeffects | `/home/igor/proj/ares/demos/retro-demoeffects` | MIT, © 2018 Johan Gardhage | 60 programs in `src/` | 13 | 47 |
| Pierre-Jean Turpeau, oldskewlish | `/home/igor/proj/ares/demos/oldskewlish/samples` | MIT (X11), © 2017-2024 P-J Turpeau | 31 samples | 8 | 23 |

Card 48 ported six more Bas sources: SCR_TXT2 (with CHARS.INC), TXTSCR2's raster bars, SCR_HUGE,
SCR_SMTH, SCR_TXT1 and SCROLL.

Of the 137 unported Bas files, 41 are tools or hardware tests by name and header (viewers,
converters, mouse, math and SVGA tests, MIDI player, list programs); the other 96 were read one by
one in the triage.

**Rules that hold for every item below**:
- **Bas's pictures are embedded** through `neutrino_embed_files`, as the HUD font is today:
  BOTS.PCX, EXPLORER.INC, the 102x32 logo in EFFECT*.PAS, GFXFX2.PCX and GFXFX2.CEL. They are
  public domain.
- **Gardhage's mask model and its five maps are used**, with a note in the notices that their
  origin is not stated.
- **Every other image is built in code.** Gardhage's other pictures, oldskewlish's textures and
  Bomberman pictures are of unknown origin, and the voxel maps are probably NovaLogic's Comanche
  maps: none of them ships.
- **Bas's TPU-only units** (u_vga, u_3d, u_pal, ...) have no source, so their routines (polygon
  fill, gouraud, fades, scalepic) are rewritten from how they are called.

## 3. Code layout: one program's effect per source

A card that shows effects from several source programs gets a directory under `effects/`, named
after the card. Its pieces:
- **One source per program's effect,** named after it: `effects/plasma/table_plasma.cc` for PLASMA1.
- **The card's own source** (`effects/plasma/plasma_effect.cc`): the registration and the key that
  moves between the effects.
- **What the effects share** (palettes, sine tables), in a source of its own.

**Inside**, each program's effect is a plain `effect_base`. The card's effect is a shared
`variants_effect` (`demos/demoscene/effects/variants_effect.hh`, decided as Q10) with these jobs:
- It makes the variant shown, one at a time, as the gallery makes one effect at a time.
- It passes update, render, formula and description through to that variant.
- It moves between the variants on Space. A variant's own keys are letters other than Space.

Options of one program's effect stay in that effect's source. Examples are #8's three fire
emitters, #15's meshes and #23's threshold styles.

**Existing cards that break the rule:**
- **#48** put four scrollers from five programs in one 631-line file. **Done in M0:**
  `effects/text_mode/` has a source each for SCR_TXT2 (with TXTSCR2's raster bars on C),
  SCR_HUGE, SCR_SMTH, SCR_TXT1 and SCROLL. What they share (the screen, 70 retraces a second,
  R) is `retrace_scroller`. Space now cycles all five in their programs' order (SCR_HUGE
  before SCR_SMTH), so S is gone, and each scroller starts fresh: TheDraw's raster bars are
  off whenever it comes round again. Otherwise the split is pixel-identical to the old file.
- **#19** is not a layout case. Its twister column, polar spiral and sine ribbon are modes of one
  effect of its own. Neither program it credits is shown: SPIRAL and SCR_SPRL are both sine text
  scrollers (an 8x8 font on a sine, coloured by the sign of the cosine). It moves to M1 (§5).
- **#40** mixes programs. "STRSCR Wobble" and "Harmonic Wobble" are STRSCR's stretch scroller
  (the second with an added sine), "EFFECT4 Accordion" is EFFECT4, and "Dual Stretcher" draws
  both at once. **Done in M0:** `effects/stretch_scroll/` has STRSCR (with the harmonic wobble
  as a second maker in its source) and EFFECT4, over a `copper_stretcher` base for the canvas,
  the backdrop and the status line. The dual mode is dropped (§11 Q11). Each stretcher starts
  fresh on Space (time, scroll, stretch, wobble, backdrop); from a fresh start each draws the
  old code's pixels. EFFECT4's status line no longer shows the stretch and wobble that only
  STRSCR's keys change.

## 4. Milestone 0: housekeeping (small)

1. **Licence notices**: `demos/demoscene/THIRD_PARTY_NOTICES.md`, with:
   - the MIT texts of Gardhage (© 2018) and Turpeau (© 2017-2024), whose code 18 cards port
     (#22–#28, #33–#37, #39, #41, #44–#47).

   The notes on the mask model's assets and on the dwitter one-liners (§10) join it with those
   cards.

   The README's Credits section names both authors. The notice lists the effects whose credits
   name a collection's programs. Three cards' credits look wrong and are checked against the
   code they port, then corrected:
   - #22 names `symwater`, which is Turpeau's sample, yet credits "Johan Gardhage & Tran"
     (Demoresearch).
   - #26 says it comes from oldskewlish too, which has no rototunnel sample.
   - #42's comment names Gardhage's `texturecube.cpp`, but its card credits only Bas and Jeroen
     Bouwens.
2. **Dead field.** `rotate3d_effect.cc` declares `m_faces` and never fills it; it is deleted.
   Hidden-line removal goes to Shaded Solids, not #3.
3. **`variants_effect`** (§3) is built, and the layout rule is applied with it to #48 (done)
   and #40 (both done). #19 goes to M1. The gallery's tests moved out of neutrino's `test/`
   into `demos/demoscene/tests/`.
4. **This plan** stays in `docs/` as the backlog; each milestone ticks its items off here.

## 5. Milestone 1: honest cards (small to medium)

Five cards credit a source they do not show. Each gets the source's real effect, in a source of
its own (§3), and its existing look keeps its own credit:

| Card | Credits | Shows today | Adds | From |
|---|---|---|---|---|
| #5 Multi-Wave Sine Plasma | PLASMA1.PAS | four sines plus a radial wave | Bas's nested table plasma `c = S1[x + S1[y+i1]] + S2[y + S1[j1]]`, with its chunky cells | PLASMA1/BIGSCREE, PLASMA, PLASMA2 |
| #8 Convection Fire | 3D_FCUBE.PAS | a floor fire with three emitters, no cube | the burning cube | 3D_FCUBE itself; Gardhage `firecube` |
| #9 Rainbow Copper Bars | COPPER5.PAS | metallic bars with a mirror floor | three single-channel R/G/B bars on sines that mix where they overlap | COPPER6 (= COPPER5) |
| #19 Spiral & Twister | SPIRAL.PAS & SCR_SPRL.PAS | a twister column, a polar spiral, a sine ribbon; no text | the two sine text scrollers: SPIRAL's 8x8 font on a 2.5-period sine, cyan/light cyan by the cosine's sign; SCR_SPRL's Amiga-style one on a 2-period sine | SPIRAL, SCR_SPRL |
| #23 Isosurface Metaballs | metaballs.cpp & blobs.cpp | the metaball field | blobs' 160 additive radial sprites wandering at random | Gardhage `blobs` |

Gardhage's burning cube brings the 3D mesh helper (I1, §7); the rest need nothing new.

**Status.** #5, #8, #9, #19 and #23 are done. Each card is a directory of sources cycled by
Space, the ports first and the card's old effect last as "the gallery's own" (its Space key
moved: #8 burst on B, #9 palette on P, #19 mode on M, #23 style on M). Each port matches a
re-implementation of its original, pixel for pixel, at one retrace or frame count, in the tests;
the burning cubes match their programs themselves.
- **#5** (`effects/plasma/`): PLASMA1 (= BIGSCREE), PLASMA and PLASMA2 are three variants, a
  source each: they differ in window, cell height (7, 5 and 2 scanlines) and palette, and
  PLASMA2's assembler shifts the cosine column by S2[j], not S1[j], and wraps at 256. A 320x400
  canvas shows the cells at scanline precision.
- **#9** (`effects/copper/`): COPPER5 on the emulated text screen, DAC entry 0 per scanline.
  COPPER6 is the same loop on 300 scanlines with a smaller sine and no grey lines, so it is no
  variant.
- **#19** (`effects/spiral_twister/`): SPIRAL and SCR_SPRL in mode 13h, quirks kept (SPIRAL
  skips its text's last character; SCR_SPRL starts with the length byte).
- **#23** (`effects/metaballs/`): blobs.cpp, and metaballs.cpp as well: the card's field was not
  its port. Both run on `retro_program` (the RETRO library's 320x240 screen at 4:3, cleared each
  frame for DEMO_Render's programs, 60 frames a second) with `retro_random` (glibc's `rand()`,
  from seed 1: the library seeds it with the time, so the originals start differently each run).
  Seed 1 stays (decided 2026-12-28): runs repeat and the tests check them pixel for pixel.
- **#5** is renamed "Sine Plasma" (decided 2026-12-28): the old name fitted only its last variant.
- **#8, decided 2026-12-28:** both burning cubes, as variants. Bas's 3D_FCUBE first: a filled,
  depth-sorted, shaded cube on a path, burning through an upward fade filter. Gardhage's
  `firecube` second: a blurred wireframe cube from his RETRO renderer, on I1. The plan's
  "firecube (= 3D_FCUBE)" was wrong: they are two programs.
- **#8, 3D_FCUBE done** (`effects/fire/`): `u_3d` ships compiled only, so its routines and
  `u_vga`'s polygon were read from the disassembly of the program built with BP 7.0 and Bas's
  BP70UNIT units, and the program, run in headless DOSBox, wrote its first 300 frames; the tests
  hold their hashes and find the frame the window shows. The program has no retrace wait; the
  port draws 70 frames a second. Jare is dropped from the credit: nothing in the collection is
  his.
- **#8, firecube done**, on I1 as decided 2026-12-28: RETRO's own pipeline ported faithfully
  (`retro_model`: the OBJ loader, rotation matrix, projection, face sort and fire wireframe;
  `retro_gfx`: fire lines and the 8-pixel blur), in its float arithmetic and order, grown with
  each card that needs more (the shaded cubes of #49, maskdemo). The original, built with the
  library and a reference main (software renderer, `rand()` from seed 1, 1/60 s a frame),
  wrote its first 300 frames; the tests hold their hashes. `retro_program` now has the
  library's framebuffer and both kinds of frame (DEMO_Render's cleared, DEMO_Render2's kept),
  each told its time.
- **Shared:** `retrace_clock.hh` (the retrace accumulator, out of `retrace_scroller`, with a
  rate), `retro_program`, `retro_random`, `retro_model`, `retro_gfx`, and `bas_3d` (`u_3d` and
  `u_vga`'s polygon, for the Bas 3D programs of #49 too).

## 6. Milestones 2–5: new cards, top tier

Each fills a gap: nothing in the gallery shows it.

| # | Card | Sources | What it adds | Needs | Size |
|---|---|---|---|---|---|
| 49 | **Shaded Solids** | Bas 3D_13H, 3DCUBE, 3DCUBESH, 3DHEXASH, 3DHOLESH, 3DL4A, 3D_LINE, 3D_TMAP1 (by Jeroen Bouwens); Gardhage flatcube, flatshadedcube, gouraudcube, phongcube, hiddenlinecube | the gallery's first opaque filled solids: 13 programs on Space (decided 2026-12-28), from face colours, depth ramps and hidden lines to Lambert, Gouraud and per-pixel Phong; 3D_13H's nine meshes (cube, bar, deca, the BAS / SVEN / L4A / LOES logos, ...) on a key of its own. A source per program (§3) | I1, I2, Phong spans in the effect; u_3d's `rrotate` and `checkfront`, u_vga's `vga_line` and `gouraud` from the disassembly | L |
| 50 | **Particles** | Gardhage `particles`, Turpeau `particle` | particle physics: 6000-particle explosions with gravity, bounces and blur glow; a fountain with wind, mass, lifespan and three brushes | additive brush into the indexed canvas | M |
| 51 | **Raycast Tunnel** | Turpeau `raycast-tunnel` | a free camera inside a tunnel: rays meet the cylinder under pitch, yaw and roll, UVs solved on an 8x8 grid and interpolated. #26 and #47 are fixed-view lookups | procedural texture (#26's generator) | M |
| 52 | **Chaos Zoom** | Turpeau `chaoszm` | the first feedback effect: each frame rotated and zoomed back into itself, noise injected at the centre, cosine palettes | reading the indexed canvas back | M |
| 53 | **Palette Fades** | Bas PALTEST, XFADE, COPPER7; Gardhage `fade` | fades on BOTS.PCX: up from black, to a blue scale, cycling, to white, back through the original; XFADE's three-colour crossfade of credits; COPPER7's text lines fading in | the engine canvas's `fade_palette`; BOTS.PCX | M |

**Status.** #49 is done (`effects/shaded_solids/`, a source per program, M2). Each port draws
its original's frames pixel for pixel, checked on every frame of a full turn in scratch and on
three frames in the tests:
- **Bas's seven** (`mode13h_program`: the virtual screen, the 6-bit DAC, 70 retraces a second)
  against the programs built with his units and run in DOSBox, their DAC read back from the
  ports. `bas_3d` gained u_3d's `rrotate` and `checkfront` and u_vga's `vga_line`;
  `solid_fills` holds the two polygon fills the programs carry (Marius Ellen's clipped one, which
  keeps its row ends between calls as the stack did, and the unclipped one).
- **3D_TMAP1** turns and projects as its program did in DOSBox; its triangles go through I2.
- **Gardhage's five** against his programs built from his source with a reference main.
  `retro_model` gained the normals (kept from vn lines, or each vertex's own), face normals,
  the light, back-face culling and the hidden-line, flat, flat-shaded, Gouraud and Phong
  renderers; `retro_poly` holds RETRO's edge scanner and its flat, Gouraud (I2) and Phong
  fills; `retro_assets` the OBJ files.

**Status.** #50, #51 and #52 are done (M3, M4). The user asked on 2026-12-28 to finish every
milestone without questions, so the choices below are mine, each open to the user's override:
- **Turpeau's samples run on `oldskewlish_program`**: his framework's 320x200 backbuffer, its
  VGA palette table, GetTime()'s milliseconds and rand() (glibc's, seed 1: no sample seeds it).
  Samples of the x86 framework run at 70 frames a second, as it waits for the VGA's retrace
  under MS-DOS; the raycast tunnel, on the older SDL-only x framework, at 60 with its main loop's
  time step. The console text and two-second pause before the screen opens are not ported.
  `oldskewlish_gfx` holds his discs, outlines, images, quadratic sprite and two palettes.
- **References:** each sample built on a stand-in for his platform layer (a fixed clock, scripted
  keys, every frame written out) and each port matched on every frame of 300 to 500, keys
  included; Gardhage's `particles` likewise with his library. The raycast tunnel no longer builds
  in his repository (its `x/math` headers moved to x86), so its reference is built from commit
  95becd9, its last. Where a sample's C is undefined (0 divided by 0, a NaN or an out-of-range
  float made an integer), the port gives what its x86 build gave, without the undefined step.
- **#50** (`effects/particles/`): `particles.cpp`, then `particle` with Space → M (flow) and
  Enter → D (drawing). `retro_gfx` gained the 4-pixel blur.
- **#51** (`effects/raycast_tunnel_effect.cc`): both algorithms on Space, each keeping its own
  camera as the sample's two sources do. Its texture is a picture of unknown origin, so the port
  maps card 26's organic ribs in amber: #26's generator moved into `tunnel_texture`, #26's
  pixels unchanged. The reference ran on that texture. The 16.16 values are 64-bit, where the
  sample's ints overflow after some 7 minutes.
- **#52** (`effects/chaos_zoom_effect.cc`): Space swaps the palettes, as in the sample.

**Status.** #53 is done (M5, `effects/palette_fades/`). My choices, each open to the user's
override:
- **Bas's programs that run from start to end are coroutines** (`retrace_task`, awaited at each
  `vretrace`) on `bas_program`, a `mode13h_program` with the routines of his u_vga, u_pal and
  u_kb units they call. The collection ships the units compiled, so their routines are decoded
  from the code BP7 linked into the programs: fades over 64 retraces of `c·k div 64` (signed and
  truncated between two palettes), cycling by one entry, `waitkey(n)` polling DOS's time of day,
  in whole seconds of the day, until it passes the caller's by n (any n but 0), then emptying the
  key buffer.
- **Enter is "a key"** for Bas's programs (PALTEST's cycling, its and XFADE's waits, COPPER7's
  end); a program that ends starts again in the same frame, and what it left in the key buffer
  goes with it, as DOS's shell would read it; XFADE runs until the card is left (Esc ended it).
  The time of day is 12:00:00.00 as the card's first run starts and moves 1/70 s a retrace, on
  from run to run as a PC's clock goes on (changed in M6, from a clock that each run started
  again: DOTS3 and SCALE seed their random numbers from it, and a restarted run should roll new
  ones): a retrace's work happens as the one before it ends, or, after a waitkey that went on as
  a second turned, at that second.
- **References:** each program compiled with Borland Pascal 7 and Bas's units in DOSBox, then
  run in a small emulator of a DOS PC (unicorn): its beam moves with the program's reads of the
  VGA status port, a DAC entry changes at its third write, and a frame is the screen and DAC at
  each retrace's start. PALTEST (1318 frames, Enter at 1000) and XFADE (2000) match on every
  frame; COPPER7's 491 frames match row by row in DAC entry 1, its text and cursor cell as the
  program left them. crt's Delay calibration, 9 frames before COPPER7's first, is not ported.
- **Gardhage's `fade`** fades BOTS.PCX centred on his 320x240 screen (20 black rows above and
  below) in place of his picture of unknown origin, and matches its 1500-frame reference.
- **BOTS.PCX ships** (embedded, `assets/`): GFXFX2's READ.ME says "this is all public domain".

## 7. Milestone 6: new cards, second tier, and shared parts

| # | Card | Sources | What it adds | Needs | Size |
|---|---|---|---|---|---|
| 54 | **Picture Scale & Mirror** | Bas SCALE, EFFECT3, EFFECT5 | BOTS.PCX bounced and squashed, flipped about each axis, mirrored four ways, zoomed; EFFECT3/EFFECT5's logo zooms | a nearest-neighbour scaler that mirrors; BOTS.PCX, the 102x32 logo | M |
| 55 | **Mode-7 Floor** | Turpeau `floor` | a perspective floor under a turning, bobbing camera, with fog done in the palette (16 colours × 16 darkness levels) | procedural floor texture | M |
| 56 | **Layered Checkerboards** | Turpeau `checkbrd` | four nested checker layers in parallax; a per-scanline sine mode; four rotozoomed layers | nothing | S–M |

**Shared parts** (demo-local, built with the first card that needs them):
- **I1, 3D mesh helper: RETRO's pipeline** (decided 2026-12-28), ported faithfully as
  `retro_model` and `retro_gfx` beside `retro_program`, not a general helper: the programs'
  float math in their order, so the ports match them. Built with `firecube` on #8; #49's
  Gardhage cubes added normals, back-face culling and the flat, Gouraud and Phong fills
  (`retro_poly`); maskdemo adds the textures. Bas's 3D programs use `bas_3d` instead.
- **I2, Gouraud fill** in the demo (`demos/demoscene/`, beside `text_mode_canvas`), one shared
  fill (decided 2026-12-28) for every Gouraud program: #49's gouraudcube and 3D_TMAP1, #42's
  Gouraud texture mode and maskdemo. It is RETRO's (decided 2026-12-28, §1): per-vertex palette
  indices interpolated across a polygon; a port matches its original only where the fills agree.
  Built on #49 as `retro_poly::draw_gouraud_polygon`, beside RETRO's flat and Phong fills.
- **I3, embedded pictures**: BOTS.PCX, EXPLORER.INC, the 102x32 logo, GFXFX2.PCX/.CEL, and the
  mask model with its maps, through `neutrino_embed_files`.

**Status.** #54, #55 and #56 are done (M6, `effects/picture_scale/`, `effects/floor_effect.cc`,
`effects/checkerboards_effect.cc`). My choices, each open to the user's override:
- **scalepic is decoded** from the code BP7 linked into SCALE, and its six-byte Real arithmetic
  with it (`turbo_pascal_real`): the System unit's software Reals for SCALE, which
  round a quotient and a product to 40 significant bits and Round's halves away from 0, and the
  80x87's for EFFECT5 ({$N+}), whose Round takes halves to even. The software Reals match a table
  BP7 wrote of `Round(i * (w / d))` for w of 320 and 200 and d and i up to 1024; the 80x87's
  match EFFECT5's pictures.
- **The 102x32 logo** is a table in `bas_logo`, as EFFECT3 and EFFECT5 declare it in their
  source, with their palette.
- **A loop that waits for no retrace draws one pass a retrace.** SCALE's turning copies and its
  random rectangles drew as fast as the PC let them; here a pass a retrace, so its frames from
  the turns on are the pictures its passes left, not a PC's frames.
- **randomize** seeds from the time of day as Turbo Pascal 7's does, from DOS's hour and minute
  (the low word) and second and hundredths (the high one), on the 12:00 clock that goes on from
  run to run; a run starts again from a seed of 0. `delay(ms)` waits round(ms·70/1000) retraces.
- **The floor's texture is made in code** (sandstone tiles), the sample's being a picture of
  unknown origin; the reference ran on it.
- **References:** SCALE's frames up to its first Enter, and its turns and zoom pass by pass,
  match the emulated PC's (1822 scalepic calls); EFFECT3's 19 and EFFECT5's 100 logo pictures
  match call by call. The floor (600 frames) and the checkerboards (900, Space at 300 and 600)
  match Turpeau's samples built from his source.

## 8. Milestone 7: modes on existing cards (the merge pass)

These are the variants the user wants kept. Each line is one mode, or a key's worth of options,
on the card named. A mode from another program goes into a source of its own (§3). Value says how
different it looks from what the card already shows.

| Card | Mode | Sources | Value |
|---|---|---|---|
| #1 Wormhole | index-map wormhole: a log-polar map over a scrolling 15x15 tile, moved by palette rotation | Gardhage `wormhole`, Bas WORMHOL1 | high |
| #4 Shaded Bobs | 100 bobs on a 3D torus path with blur feedback: a glowing torus | Gardhage `dottorus2` | medium |
| #5 Plasma | PLASMA3's checker of c and c+16; PLASMAT's rainbow palette | PLASMA3, PLASMAT | medium |
| #5 Plasma | a plasma computed once and moved by palette cycling | Gardhage `plasma2` | medium |
| #5 Plasma | four plasma versions crossfading across four palettes | Turpeau `plasma` | medium |
| #6 Starfield | three-layer horizontal parallax | Gardhage `stars` | high |
| #6 Starfield | the star volume tumbling on three axes while it streams | Bas ROT2 with ROTATE2, Gardhage `stars3` | medium |
| #6 Starfield | streaks with fade or blur trails | Turpeau `starfld` | medium |
| #6 Starfield | 300 stars flying at the viewer around the GFXFX2 logo in a corner | Bas 3D_STARS (GFXFX2.CEL) | low |
| #8 Fire | a fire seeded by a logo or by text drawn in a font | Gardhage `firelogo` | high |
| #8 Fire | the 8-neighbour blur, and the extra "taller" convection pass | Gardhage `fire`, Turpeau `fire` | low |
| #9 Copper | the growing-bands raster as a still backdrop; COPPER4's dithered ramp with a shadowed title | COPPER/COPPER2/COPPER3, COPPER4 | low |
| #10 DYPP | DYCP: whole characters on a sine, the C64 classic | Bas DYCP | high |
| #10 DYPP | the Unreal-style dot-matrix scroll: unfilled dots moving in x and y, slanted | Bas SCR_SIN (SINSCR2 is its copy) | high |
| #10 DYPP | the plain scroll with row stripes or gradients | Bas GRAPHSCR, VGASCROL, SCR_VGA | low |
| #11 Julia | the Mandelbrot set with a panning zoom | Gardhage `mandelbrot` | high |
| #11 Julia | FRACZOOM's precomputed zoom played back and forth; FRACT3A's c = 0.3−0.5i as a preset | Bas FRACZOOM, FRACT3A | low |
| #14 Lissajous | seven 3D knots as additive splats with phosphor fade | Turpeau `lissajou` | high |
| #14 Lissajous | a two-sine dot chain with 10 delayed shades | Bas PLOT | medium |
| #14 Lissajous | random integer-ratio figures in striped ramps, re-rolled on a key | Bas SCRSAVER, DOTS3 | medium |
| #14 Lissajous | a 360-point parametric sine curve of dots | Gardhage `linedance2` | low |
| #17 Bounce | the jelly ball's damped spring wobble `exp(-6t)·cos(16πt)` | Turpeau `bball` | low |
| #19 Twister | the twist scroller: text wrapped on the twisting bar | Gardhage `twister2` (text from a font replaces its PCX) | high |
| #19 Twister | outline and drop shadow | Turpeau `twister` | low |
| #23 Metaballs | outline, terraced, black-core and contour styles, plus a shininess key | Turpeau `metaball` | medium |
| #23 Metaballs | a lit palette with a specular term | Gardhage `metaballs2` | low |
| #26 Tunnel | the bent, off-centre wormhole map with palette fades between textures | Turpeau `wormhole` | medium |
| #31 Sprites | the opaque Phong "bob snake", the count growing over time | Turpeau `bobs` | medium |
| #31 Sprites | ring sprites over a scrolling pattern; 100 balls; 200 solid sprites | Bas SPRITES, SPRITES1, SPRITES3 | low |
| #40 Stretch Scroller | the logo melt: columns dripping off at staggered times | Bas EFFECT2 | medium |
| #40 Stretch Scroller | a plain centred credits roll in rainbow colours | Bas SCR_UP | low |
| #40 Stretch Scroller | the real EXPLORER logo, and the 102x32 logo instead of today's made-up badge | Bas STRETCH (EXPLORER.INC), EFFECT*.PAS | medium |
| #41 Glenz | flat light, the back faces at half | Gardhage `glenzshadedcube` | low |
| #42 Texture Cube | textures redrawn every frame: a live plasma, scrolling text | Gardhage `plasmacube`, `scrollercube` | medium |
| #42 Texture Cube | Gouraud-shaded GFXFX2.PCX with breathing UVs | Bas 3D_TMAP3 | medium |
| #44 Dot Flag | the 102x32 logo as dots smeared by row and column sines, never cleared | Bas EFFECT | low |
| #48 Text-Mode | other block sizes and speeds: 5x3 grey blocks, the 8x8 font at 1x2, smooth 8x8, the 2-px dash sine, one column a retrace | Bas BIGSCROL, CHARTEST, SMTSCR, SCRBUMP, SCROLL2 | low |

**Not merged: identical copies.** These show the same picture as a card, so a mode would add
nothing. Override any line if you see a difference worth a mode:
- Bas:
  - 3DXHEX, 3DXHEXLS, 3D_MDX1, CUBE: all among #49's meshes.
  - ROT4, ROT5, ROT8, ROT9: #38, #16, #3.
  - DYPP (#10), WORMHOL2 (#45).
  - FRACTAL, FRACTAL1, FRACTAL2: #11 at ET4000 resolutions.
  - PLOT3, PLOT4: PLOT at 640x480; SVGA256.INC is missing.
  - COPPER1 (= COPPER2), RASTER (#9).
- Gardhage: distortlogo (#46), dotball, dottorus (#33), dottunnel2 (#45), julia (#11), lens (#7),
  plane (#47), plasma (#5), ripples (#37), scroller (#10), shadebobs (#4), stars2 (#6),
  texturecube (#42), twister (#19), wirecube (#3), voxel (#2; its maps must not ship).
- Turpeau: dotunnel (#45).

**Status.** Every row above is done (M7), a source per program in the card's directory under
`effects/`, the card's registration naming them all. Each port is checked frame for frame
against its program, from the frame the program started at: Bas's built with BP7 and his units
and run in an emulated PC, Gardhage's built with RETRO on a fixed clock of 60 Hz, Turpeau's
built with his framework on a fixed clock of 70 Hz with the keys pressed at the same frames. A
few frames of each are tests. My choices, each open to the user's override:
- **Folded in, not ported apart:** COPPER2 and COPPER3 are T in COPPER's source (one loop, three
  colours and lengths); SCROLL2 is T in SCROLL's (one cell a retrace instead of two); FRACT3A is
  FRACZOOM's third picture, the same set at the same window; ROTATE2 is ROT2's rotation and adds
  no picture; SCRSAVER is DOTS3 on `crt`.
- **A loop that waits for no retrace draws a step a retrace,** as on M6: FRACZOOM a column a
  retrace (its six pictures take 27 s; its back-and-forth playback is its program's), EFFECT2 a
  pass a retrace, EFFECT's smear a pass a retrace of 60 Hz on its 640x480 screen. EFFECT2's
  passes and EFFECT4's steps are checked picture by picture, in their order, against the
  emulated PC's.
- **`delay` keeps the rest of a frame for the next call,** so a run of short delays waits as
  long as the program's did; SCALE's references still match.
- **EFFECT4 is the program's,** the made-up badge removed; STRETCH reads EXPLORER.INC's typed
  constants at run time (`pascal_bytes`), the file embedded as Bas wrote it.
- **3D_TMAP3** fills on I2 with u_vga's texel plus intensity, a frame a retrace, checked against
  the program's 110 polygon calls; GFXFX2.PCX is embedded.
- **Cards 41 and 44 named a program they did not show:** glenzcube.cpp and dotflag.cpp are
  ported, and the effects they showed are labelled the gallery's own, as are #42's cube and a
  second STRSCR on #40 whose wobble adds a moving sine.
- **#48's new scrollers** are checked against the emulated PC's text screen (its CRTC and
  attribute registers, BIOS scrolls and fonts added for them): SMTSCR's 9-dot panning values
  0, 3 and 6 are written as it writes them, and its write of CRTC register 5 leaves the end of
  horizontal blanking at 2, which blanks the first two columns, as on a VGA. SMTSCR asks INT
  10h AX=1130h for its BH=1 table, the INT 43h vector, and reads 8 bytes a character; the BIOS
  leaves the 8x8 font there, so the port draws the 8x8 font. CHARTEST and SCROLL2 are not
  checked: they need Bas's `tpfast` unit, which the collection lacks. EFFECT needs a BGI SVGA
  driver and is not checked either.
- **The fonts:** the text-mode references ran on onyx_font's CP437 fonts as they were then.
  onyx_font now has IBM's glyphs, as VileR's Ultimate Oldschool PC Font Pack gives them (13
  glyphs of the 8x16, 34 of the 8x14 and 8 of the 8x8 changed, 'S' of the 8x8 among them).
  Where a reference frame showed a changed glyph, COPPER7's from frame 100 and SCR_UP's from
  frame 400, the hash is the port's own on the current fonts; the port reads the glyphs as the
  program did.

## 9. Skipped, with the reason

| Reason | Sources |
|---|---|
| tools, viewers, converters | Bas: CHARSET, MAKESET, CONV, CONVERT, DECODE, ENCODE, UUDECODE, PAKPIC, PCXVIEW, VIEWPCX, VIEWGIF, VIEWSCI1, VIEWSCI2, PV, PICLOAD, PICLOAD2, PUTPIC, PUTINC, SAVEPCX, DATLOAD, MAKEARR, MAKEARRY, MAKEINC, MAKETAB, L, LIST, MP2. Turpeau: ansi-viewer, font, mod-player. Gardhage: font |
| tests and benchmarks | Bas: POLYGONS, HORLINE, CHECKSIN, TESTTXT, TESTBLNK, FILLTEST, MOUSE, MOUSETST, MOUSTEST, TXTMOUSE, CHECKEYS, MATH, TSTMATH, FASTMATH, POWERS, REFRESH, SWITCH, 640X480, MODEX, SVGA, WALLPAPR, PUTPIXEL, OVERSCAN, RASTER2, GAMESPR, CANNON. Gardhage: conio, paint, whitenoise, template_main, template_retromain. Turpeau: basic, triangle, wnoise |
| broken or unfinished | Bas: DYPPPP ("failed"), HSCROLL (broken wrap), SCROLLUP (never draws its text), SCR_HRES (needs a text file). Turpeau: breakout |
| the user's choice | Bas: TSTSCR (typing into #48's TheDraw scroller); MINIGAME and its older copy MINIGAM2 (a mouse shoot'em-up) |
| covered by other cards | Gardhage: linedance (#40, #30) |

## 10. Milestone 8: the larger cards

| # | Card | Sources | What it adds | Needs | Size |
|---|---|---|---|---|---|
| 57 | **Mask** | Gardhage `maskdemo` | the gallery's only real model, a 1612-triangle mask. Keys switch dots, wireframe, texture, texture with flat / Gouraud / Phong-environment shading, metal environment map and Phong environment map; a bump-map toggle. Its palette is built by median cut, with a 32-level shade table | an OBJ loader for v/vt/vn/f triangles, the median-cut palette and shade table, texture / environment / bump spans; mask.obj and five 256² maps embedded, with the note | L |
| 58 | **Dwitter One-Liners** | Turpeau `dwitter` (27 dweets by dwitter.net users) | size-coding: 27 effects of at most 140 characters of JavaScript each, through a `fillRect` shim on a virtual 1920x1080 canvas, Space to cycle. Each dweet is credited by author and dweet, in its own source (§3) | the shim; per-dweet credits; the note in the notices that dwitter.net states no licence | M |

**Status.** #57 and #58 are done (M8, `effects/mask_effect.cc`, `effects/dwitter/`). My choices,
each open to the user's override:
- **maskdemo is a faithful port of RETRO's pipeline,** grown from I1: the median-cut palette and
  its shade table (`retro_color`), RETRO's PCX loader keeping the file's last 768 bytes as the
  palette (`retro_image`), its 8x8 font for the help text (`retro_font`), and its texture,
  environment and bump fills (`retro_poly`), each in the library's float and double math.
- **The keys are read as the program reads them:** a key pressed since the last frame acts once,
  in the program's order; a turn key acts while held. The O key, missing from the help text, is
  kept.
- **The faces' colour is 0:** the library leaves a model's face colours as its allocation left
  them, and glibc gives an allocation that large zeroed.
- **A pixel past a row's end lands on the next row,** as RETRO_PutPixel writes it, and one off
  the screen is not written.
- **No undefined behaviour and no freeze where the mask passes the eye's plane** (',' held about
  a second): every float made an int goes through one x86 conversion (`x86_conversion.hh`,
  shared with tumbling_stars and the dweets); RETRO's walks along an edge or a row stop at the
  screen's end and take the steps more than 4096 pixels before it at once (RETRO walks up to
  2^31 of them, 10 s for one frame of the original); its lines are stepped in 64 bits over the
  screen only, exactly; a map coordinate of no number, from a normal of no length, throws where
  RETRO reads outside its map (its indices wrap in 32 bits as RETRO's do, so a row of no number
  reads row 0), and its bump fills draw 0 there as RETRO's do. Only frames with a corner by the
  eye's plane can differ from the program's.
- **The dweets are named after the sample's functions,** a source each (`u00.cc` ... `u26.cc`,
  `uu16.cc`), shown in the sample's order, u26 first; the descriptions start "dwitter u26".
- **Each dweet starts at t = 0 when it is shown;** the sample's clock runs on from dweet to dweet.
  Its globals start at 0 each time, as the sample's are reset.
- **The x86 build's conversions:** a double made an int is truncated, or -2147483648 past an
  int's range or for no number; a colour is that int's low byte. A dweet that divides by zero
  gets IEEE 754's infinity or no number, as on x86.
- **Credits:** each dweet's from the sample and dwitter.net's API, its author and dweet number,
  in its description, the README and the notices, with the note that dwitter.net states no
  licence.
- **References:** maskdemo matches the program built with RETRO on a fixed clock over 1800
  frames, through every mode and key, and over 400 frames with ',' held but for the 5 with a
  corner more than 4096 pixels before the screen (all 400 with the jump turned off); RETRO's
  own fills, cut, walks and lines, run on fixed inputs, pin the unit tests. Each dweet matches
  the sample built with Turpeau's framework on a fixed clock over 2100 frames.

## 11. Questions

**Answered by the user, 2026-12-28:**
1. Embed Bas's public-domain pictures? **Yes.**
2. Add `THIRD_PARTY_NOTICES.md` with both MIT texts, and both names in the README credits? **Yes.**
3. Gouraud fill in the engine canvas or in the demo? **In the demo.**
4. Hidden-line removal on #49 or on #3? **#49, Shaded Solids.**
5. TSTSCR's typed-in scroller on #48? **Skip it.**
6. dwitter? **Port the one-liners, with a note.**
7. New cards continue from 49? **Yes.**
8. MINIGAME? **Not needed.**
9. maskdemo? **Port it with its 3D model and texture maps, with a note.**
10. The shape of a card with several programs' effects? **A shared `variants_effect`** (§3).
11. #40's "Dual Stretcher", EFFECT4's accordion and STRSCR's scroller on one screen, which fits
    neither program's source? **Drop it.**

## 12. How each item is done

- **Card.** `.original_file` names every source the card shows; `.author` names every author;
  description and controls hint fit the card (CP437) and HUD (DejaVu Sans Mono) fonts.
- **Port.** Faithful to the source. Deviations, including original bugs written as intended, are
  listed in the effect's header and README section. One program's effect per source (§3).
- **Tests** in `demos/demoscene/tests`, a file a card under `effects/` and a library under
  `lib/`:
  - the card count;
  - each mode reachable by its key, with distinct, glyph-checked formulas and descriptions;
  - unit tests for shared parts (I1, I2, the OBJ loader), killed mutations for them.
- **Review.** A reviewer pass, then fixes; clang-18 `-Wall -Wextra -Wshadow` clean; lines of at
  most 120 characters; screenshots checked.
- **README.** An effect section for a new card, a line in the card's section for a new mode.
- **Website: not part of this plan;** it gets its own cycle.

## 13. Order and size

| Order | Milestone | Size | Waits on |
|---|---|---|---|
| 1 | M0 housekeeping: notices, dead field, `variants_effect`, layout split of #48 (done) and #40 | S–M | — |
| 2 | M1 honest cards (#5, #9, #19, #23 first; #8 with I1) (done) | S–M | — |
| 3 | M2 Shaded Solids (#49), growing I1, with I2 (done) | L | — |
| 4 | M3 Particles (#50) (done) | M | — |
| 5 | M4 Raycast Tunnel (#51), Chaos Zoom (#52) (done) | M + M | — |
| 6 | M5 Palette Fades (#53) (done) | M | — |
| 7 | M6 Picture Scale & Mirror (#54), Mode-7 Floor (#55), Layered Checkerboards (#56) (done) | M + M + S | — |
| 8 | M7 merge pass, high-value rows first (done) | many S | — |
| 9 | M8 Mask (#57), Dwitter One-Liners (#58) (done) | L + M | — |

With M8 done the gallery has 58 cards, and every non-skipped source in the three collections
is credited on one of them.
