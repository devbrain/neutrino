# Neutrino Simplex (`neutrino::simplex`)

Design proposal for small interactive programs inspired by olcPixelGameEngine.

**Status:** the runtime facade is implemented as `neutrino::simplex::application`,
with `SIMPLEX_MAIN` as its entry point. Sections 2 and 3.5 describe that runtime
and its input contract. Simplex is for rapid prototyping and is meant to be dead simple, like
BGI or the old DOS VGA libraries: a program draws on one screen of CPU pixels with the
application's own calls, 256 colours with the VGA palette unless it asks for true colour
(sections 3.1 and 3.4, decided 2026-12-26). The starfield (section 6.1) and the
oldschool intro (section 6.5) are built; the other programs of section 6 remain proposed work.
This document called the facade Playground until 2026-12-20, when the user named it
Simplex. "SDL++ Simplex" below is the older SDL++ module of that name, now retired
(section 5.3).

## 1. Purpose and scope

Simplex should make a short experiment easy to start: create one class, choose
a logical canvas size, and implement a frame callback. Its intended uses include
pixel art, cellular automata, raycasting, procedural graphics, and educational
visualizations. A first program should need one source file and no external assets.

The useful lessons from the inspected olcPixelGameEngine checkout are its small
lifecycle, persistent CPU pixel screen, accessible input, embedded font, and images
drawn on the screen. Simplex keeps that model and adds a 256-colour screen with a live
palette, as the DOS VGA libraries had.
It does not promise OLC source compatibility or identical rasterization.

Simplex is also the successor to SDL++'s Simplex module, whose name it took. Migrate its distinct
capabilities into reusable Neutrino components, expose convenient Simplex APIs,
and retire SDL++ Simplex once its consumers and useful examples have migrated.
**Simplex must have no SDL++ Simplex dependency**, including during its implementation.

The first version includes:

- One window with a fixed logical resolution, uniform integer scaling, and resize support.
- One `on_create()` callback, one `on_update(dt, input)` per frame with the frame's elapsed time (as olcPixelGameEngine's `OnUserUpdate`), and one shutdown hook.
- A persistent CPU screen, 256 colours or true colour, clipped primitives, CPU image blits,
  and embedded text.
- Keyboard and mouse polling in logical canvas coordinates.
- Image loading through the existing Neutrino image loader.

Mesh effects, motion sequencing, and the optional WGT asset loader follow the
initial screen work as part of the SDL++ Simplex migration. Audio conveniences,
fixed-step callbacks, render targets, layers, and richer text can follow concrete
examples. These additions should not delay the four small programs in section 6;
finishing those programs alone does not complete SDL++ Simplex's retirement.

Optional image resizing and pixel-art presentation filters use the existing
`scaler` library. Scaler remains a separate library owning those algorithms;
Neutrino supplies adapters and Simplex supplies a convenient interface.

### 1.1 SDL++ Simplex succession and component destinations

The sibling `lib_sdlpp` repository already contains `simplex`, an earlier small-game
layer with substantial overlap. Preserve useful behavior while consolidating its
implementation into Neutrino. SDL++ Simplex source paths in this table are relative to
`lib_sdlpp`; links point to existing Neutrino replacements.

| SDL++ Simplex component | Decision | Destination and evolution |
| --- | --- | --- |
| `sprite_mesh` and effects (`include/simplex/mesh.hh`, `include/simplex/effects.hh`) | Migrate | Reusable mesh/deformation components in Neutrino's video layer; Simplex queues their rendering using managed texture handles. |
| Movement queue and easing (`include/simplex/sprite.hh`, `src/simplex/sprite.cc`) | Extract | A small Neutrino motion-sequence utility independent of sprite images, animation clocks, and renderers. |
| CPU fire buffer and upload (`examples/simplex/example_fire.cc`) | Generalize | Simplex's persistent CPU canvas, dirty upload, logical presentation, and managed shutdown. |
| WGT loader (`src/simplex/sprite_atlas.cc`) | Migrate separately | An optional Neutrino asset loader using `lib_bstream`, producing CPU image/atlas data before GPU upload. |
| Atlas ownership, frame rectangles, and collision masks (`include/simplex/sprite_atlas.hh`) | Replace with existing components | [CPU atlases](../include/neutrino/video/atlas/image_atlas.hh), [GPU atlases](../include/neutrino/video/atlas/atlas.hh), and [bitmasks](../include/neutrino/video/image/bitmask.hh); add only missing conveniences. |
| Frame animation (`include/simplex/sprite.hh`) | Replace with existing components | [Sprites](../include/neutrino/video/sprite/sprite.hh) (`sprite`, `sprite_builder`) and their [`sprite_instance`](../include/neutrino/video/sprite/sprite_instance.hh) playheads. |
| Collision math and display bridge (`include/simplex/collide/shapes.hh`, `include/simplex/collide/bridge.hh`) | Consolidate | Existing [Neutrino physics geometry](../include/neutrino/physics/geometry/shapes.hh); preserve useful test cases and explicit coordinate conversion, without another collision implementation. |
| Application and primitive wrappers (`include/simplex/simplex.hh`, `src/simplex/simplex.cc`) | Retire after consumer migration | Neutrino's application adapter and existing SDL++/Neutrino rendering operations, with the CPU/GPU distinction defined below. |
| `dp` and duplicate geometry (`include/simplex/dp.hh`, `include/simplex/geometry.hh`) | Retire after consumer migration | Existing Neutrino geometry and logical canvas coordinates; remove process-wide scale from the migrated API. |
| Examples and tests (`examples/simplex/`, `test/simplex/test_collide.cc`, `test/video/test_sprite_atlas.cc`) | Port selectively | Simplex demonstrations and Neutrino component tests with meaningful behavioral assertions and portable assets. |

SDL++ Simplex currently submits its primitives directly to the GPU renderer. Its base
`on_render()` presents the frame, so its basic example can draw during `on_update()`.
Neutrino clears the backbuffer before scene rendering; that execution pattern
cannot be transferred unchanged. SDL++ Simplex's `dp` conversion also rounds after
applying a process-wide display scale, while Simplex uses a fixed logical
canvas and lets SDL handle presentation scaling. Even the free `draw_sprite()`
helper converts positions through `dp::px()`; its explicit scale argument alone
does not remove that dependency.

The fire example proves that a CPU buffer plus texture upload already has a local
precedent. It is implemented inside the demo, however, rather than exposed as a
reusable persistent canvas. Simplex's screen generalizes that path (section 3.1). Review the demo's
failure paths before reuse: texture creation can return early while subsequent
updates still assume an initialized CPU buffer. It also selects linear sampling,
which must change to nearest-neighbor for the proposed pixel-art presentation.

For migrated SDL++ Simplex capabilities, the ownership rule is one implementation in
Neutrino, accessible to both regular scenes and Simplex. SDL++ provides its low-level
surface, texture, renderer, and input facilities. Migrated code must not include
SDL++ Simplex headers, retain its global scale, or link its library. Do not derive from
both application classes or run two event loops.

**SDL++ Simplex is retired (2026-12-20).** The user judged its essentials migrated and had it
removed from SDL++ before the rest of this table was done; §5.3 records what was ported,
what was replaced, and what was retired with it. The last SDL++ commit that still holds
it is `f7dc342`, where the retired parts can be recovered from.

### 1.2 Contracts for the distinctive components

**Mesh effects.** Preserve subdivided sprite meshes, horizontal/vertical waves,
skew, taper, pinch/punch, and projected rotation. Keep undeformed geometry as a
baseline and apply each frame's effects to a fresh working copy; intentional
composition within a frame must not accidentally accumulate across frames. Use
logical coordinates and explicit texture ownership. Queue an owned snapshot of
the final vertices/indices, or an equivalent immutable payload, so modifying the
source mesh after submission cannot alter an earlier draw command. Keep UVs and
texture sampling explicit. SDL++ Simplex's current `perspective_effect` is geometric
tapering; it does not establish OLC-equivalent perspective-correct texturing.

**Motion sequencing.** Extract relative offsets, durations, easing, cancellation,
and propagation of unused elapsed time into subsequent steps. A proposed
`neutrino::motion_sequence` advances a position without owning an image or animation
clock, so it can drive a sprite, camera, label, or particle. Use explicit elapsed
seconds and documented coordinate units. Define zero-duration steps as immediate,
reject negative/non-finite durations and deltas, and verify finite easing
results. Test a delta crossing several steps, cancellation, and completion. Use
Neutrino's existing animation machinery for frame playback; the sequence must not
introduce a second animation clock for the same sprite.

**WGT assets.** Split file decoding from atlas packing and texture creation. Use
`lib_bstream` with explicit byte order, validate supported versions, bound reads
and allocations, and check dimension/product overflow before allocating pixels.
Preserve the file's sprite identifiers, empty slots, palette information, and
transparency semantics through the CPU representation or explicit metadata. Use
existing Neutrino atlas construction for upload. This is an optional asset-format
API; Simplex startup and generated examples must not require WGT files.

**Tests and examples.** Port the intent of existing tests and reconcile overlapping
coverage with Neutrino. Several current mesh/effect checks only verify vertex
count after applying an effect. Add assertions for expected positions, UVs,
identity settings, and repeated-frame behavior. Atlas, motion, and loader tests
should cover lifetime, timing, sparse sprite identifiers, and malformed/truncated
input. The new canvas, input mapping, and shutdown contracts still need their own
checks. Replace machine-specific asset paths in migrated demos with generated or
bundled assets, or an explicit optional command-line path.

### 1.3 Reuse Scaler for image resizing

The sibling `scaler` repository provides whole-image CPU resizing, pixel-art
filters, an algorithm capability database, and OpenGL GPU implementations.
Borrow OLC's convenient image operations while keeping scaling algorithms in
Scaler. The first Simplex version still works without this optional integration.

| Operation | Implementation owner | Simplex responsibility |
| --- | --- | --- |
| Resize a CPU surface or generated image | Scaler CPU algorithms | Adapt the surface, validate dimensions and format, and reuse output storage where possible. |
| Filter the canvas with EPX, HQ, xBR, or another supported algorithm | Scaler through a Neutrino adapter | Select a supported algorithm/backend/factor and cache the presentation result. |
| Ordinary nearest-neighbor presentation | Existing SDL renderer | Fit the logical canvas into the window without invoking a separate resize pass. |
| Sample one image value at arbitrary UV coordinates | A small image-sampling utility | Define nearest/bilinear sampling and clamp, repeat, or transparent-border addressing. Whole-image resizing does not directly provide this API. |

Relevant source paths, relative to `scaler`, are
`include/scaler/unified_scaler.hh`, `include/scaler/algorithm_capabilities.hh`,
`include/scaler/sdl/sdl_image.hh`, and
`include/scaler/gpu/sdl/sdl_texture_adapter.hh`. Consult the capability database
and implementation for supported factors; do not assume every filter supports
the same scales on CPU and GPU. If interpolation helpers can be shared with the
UV sampler, extract them at the appropriate library boundary rather than resizing
an entire image to answer a single sample request.

Two integration gaps in the inspected code must be handled explicitly:

- The CPU SDL adapter uses `uvec3`, `SDL_GetRGB`, and `SDL_MapRGB`, discarding source
  alpha. It is suitable for an explicitly opaque presentation buffer. General
  transparent sprite resizing needs alpha-preserving support in Scaler and tests
  for transparent edges; do not silently make sprites opaque.
- The GPU SDL adapter requires an OpenGL renderer. Its presence does not establish
  support for SDL's other renderer backends. Start with portable CPU filtering;
  enable GPU filtering only when backend, context, algorithm, and factor support
  have been verified. Backend resources must follow Neutrino's teardown lifecycle.

## 2. Runtime architecture

### 2.1 Composition and the current engine API

[`simplex::application`](../include/neutrino/simplex/application.hh) owns a private
`application_adapter` derived from `neutrino::application`. The facade defines the
user's boolean continuation callback; the adapter integrates it with the engine's
window, services, and final SDL callbacks. The facade is default constructible; its
settings come through setters, which
[`SIMPLEX_MAIN`](../include/neutrino/simplex/entry_point.hh) calls with its arguments.
The adapter is made from them at startup, and `SIMPLEX_MAIN` drives startup and shutdown.

Like every Neutrino application, the adapter runs a scene: its `create_initial_scene()`
installs one built-in `simplex_scene`, whose `render` draws the screen. The user's
`on_update` runs once per frame from the engine's frame hook, an engine-internal call
(`detail::application_internals`) that the adapter installs: the scene's `fixed_update`
does nothing. The adapter keeps the screen and the user lifecycle (`on_create` in
`ready()`, `on_update` in `run_update()`, `on_destroy` in `teardown()`). The user's
callbacks run with no scene current and the engine's drawing refused (section 3.1); an
engine render inside one, such as `screenshot()`, makes its own scene current.

```mermaid
classDiagram
    application <|-- application_adapter
    base_scene <|-- simplex_scene
    simplex_application *-- application_adapter : owns
    application_adapter --> simplex_application : lifecycle callbacks
    application_adapter ..> simplex_scene : initial scene
    application --> application_adapter : frame hook (run_update)
    simplex_scene --> application_adapter : present
    class simplex_application {
        +set_canvas_size(width, height)
        +set_title(title)
        +set_scale(scale)
        +set_palette(pal)
        +set_true_color(on)
        +arguments()
        +draw_point(x, y, c)
        +draw_text(x, y, text, c)
        +on_create() bool
        +on_update(dt, input) bool
        +on_destroy() void
    }
    class application_adapter {
        #ready()
        #create_initial_scene()
        #teardown()
        +run_update(dt, input)
        +present()
        +rethrow_failure()
    }
    class simplex_scene {
        +render()
    }
```

The engine keeps common frame bookkeeping in its final callbacks:

- `application::on_update()` dispatches audio callbacks, advances sprite animations,
  captures one input snapshot, fires the global actions, runs the frame hook (simplex's
  `on_update`) with what they left of the snapshot, and runs the scene stack's
  fixed-step scheduler.
- `application::on_render()` clears the renderer, renders the scene stack,
  presents the frame, and clears transient gamepad input. SDL++ clears keyboard
  and mouse transients when iteration completes.
- `application::handle_event()` maintains gamepad state, detects render-space size
  changes, calls `resize_scene(size)` when the size changes, and calls `event(e)`.
  The default hooks notify the scene stack; a scene that throws there ends the
  application (R57). Overrides replace scene dispatch; they can explicitly call the
  base implementation to retain it.
  Initial scene sizing still occurs when a scene enters or resumes; a custom
  application can query `render_size()` in `ready()` for its initial size.

The scheduler and the stack render are engine internals, not hooks: a scene that
throws in them ends the application (R57), and they exit when the stack becomes
empty. The adapter catches a failure of the user's callbacks itself, stops the
application and records the failure; after every iteration the entry point calls
the adapter's `rethrow_failure()` and reports a recorded failure as `SDL_APP_FAILURE`.

Events and resizes reach the simplex scene through the default hooks and are
ignored there: input comes from the frame snapshot, and SDL presentation scales
its fixed screen. A render device reset loses no pixels: the screen is uploaded again.

The adapter does not resample input: pointer mapping uses the window's presentation
settings.
Cleanup runs in `teardown()` while engine services are alive.

### 2.2 Configuration and lifecycle

Current public lifecycle API, in `neutrino::simplex::application`:

```cpp
application(); // the settings come from the setters
void set_canvas_size(int width_px, int height_px); // required
void set_title(std::string title);                 // default: empty
void set_scale(float scale);                       // default: 1
void set_fullscreen(bool fullscreen);              // default: windowed
void set_vsync(bool vsync);                        // default: on
void set_palette(const palette& pal);              // default: the VGA palette
void set_true_color(bool on = true);               // default: 256 colours
neutrino::dim canvas_size() const noexcept;        // {0, 0} until set
const std::vector<std::string>& arguments() const noexcept;
virtual bool on_create(); // default: true
virtual bool on_update(float dt, const neutrino::input_snapshot& input) = 0;
virtual bool on_close_requested(); // default: true
virtual void on_destroy(); // default: no-op
```

The fullscreen and vsync setters and the close hook close olcPixelGameEngine parity gaps
(decided with the user 2026-12-25). `set_vsync` takes a bool, on or off as olc's
`Construct` does; adaptive vsync stays with `application_config`. At runtime the window
switches with `neutrino::toggle_fullscreen()`.

Include `<neutrino/simplex/entry_point.hh>` in the main source file and use
`SIMPLEX_MAIN(DerivedApplication, width_px, height_px, title[, scale])`: a subclass needs
no constructor to pass the settings on (decided 2026-12-20). The macro default-constructs
the class, then calls the setters with its arguments, so they win over what the
constructor set. The setters are for before startup only: a call once startup has begun
fails (ENFORCE); at runtime the title changes with `neutrino::set_window_title()`. The
command line is read with `arguments()`, from `on_create()` on.

`set_canvas_size()` refuses dimensions that are not positive and `set_scale()` a scale
that is not finite and positive (`std::invalid_argument`); a construction that throws
fails startup. At startup the adapter is made from the settings: no canvas size, or
scaled window dimensions that do not fit an `int` or truncate to nothing, fail it before
SDL starts. A scale left out of `SIMPLEX_MAIN` keeps the constructor's. Logical
dimensions remain `width_px` by `height_px`; the initial window dimensions are
multiplied by scale and fractional window points are truncated. Presentation uses
integer scaling. Uniform scale is intentional. HiDPI can change the window's physical
pixel size.

The entry point owns the user object and initializes SDL, the window, renderer, and
engine services before calling `on_create()`. It tears down the runtime and user object
while SDL is still available. There is no separate `construct()` / `start()` API.

| Engine hook | Adapter responsibility |
| --- | --- |
| `ready()` | Make the screen (its pixels, palette and texture), then enter `on_create()`. |
| `create_initial_scene()` | Install the `simplex_scene`, which draws the screen in its `render`. |
| frame hook | Once per frame, after the global actions and before the scene stack's fixed steps, while the simplex scene is on the stack: forward the frame's `dt` and snapshot to `on_update(dt, input)` with the engine's drawing refused, and stop if the callback returns false. |
| scene `render` | Upload the screen if it changed, then draw it. A failure is recorded for `rethrow_failure()`, like an `on_update` failure. |
| `teardown()` | Stop callbacks, invoke the user's shutdown hook when applicable, and release the screen while services are alive. |

Returning false from `on_create()` means initialization failed and produces
`SDL_APP_FAILURE`. Returning false from `on_update()` requests a normal exit;
do not promise presentation of that frame's screen changes. Closing the window
is also a normal exit, unless `on_close_requested()` returns false: it is asked when
the window's close button or the system (SIGINT, SIGTERM) asks the program to quit,
between `on_create()` and the end, as olcPixelGameEngine's `OnUserDestroy` is, and false
keeps the program running. It is a separate hook (decided 2026-12-25) so that
`on_destroy()` stays the cleanup that runs once; it is not asked after `on_update()`
returned false, and drawing belongs in `on_update()`. It rests on the engine's
`application::on_close_requested()`, which every application has. No further user frame
callbacks run after a stop request.

Call `on_destroy()` exactly once if `on_create()` was entered, including when it
returns false or throws after creating resources. Do not call it if startup
failed before entering `on_create()`. Internal cleanup must run in both cases.

Uncaught creation or frame-callback failures reach the entry point and become
`SDL_APP_FAILURE`. The adapter catches them itself, stops the application and
records the exception; the entry point rethrows it after the iteration, or after the
event for `on_close_requested()`, and reports it. A call of the engine's drawing from a
callback fails the same way. Exceptions from `on_destroy()` are logged and
contained so resource cleanup completes; cleanup is never retried. User virtual
callbacks are not invoked from the facade's destructor.

### 2.3 Frame timing

`on_update` runs once per frame, as olcPixelGameEngine's `OnUserUpdate` does. `dt` is
the seconds since the previous frame as the engine measured them, not clamped: a stall
(a dragged window, a debugger, a slow load) arrives as one long frame, and a program
that moves things by `speed * dt` caps it itself where that matters (section 6.1 plans
that for the starfield). The engine's `fixed_step_config` paces the scene stack's fixed
steps, not this call. Each update receives the frame's input snapshot, edges included,
so a press shows in exactly one update.

**Behaviour change (2026-12-20):** from M1 (D6) `on_update` ran on the engine's fixed
tick (1/120 s by default, zero to several times a frame, edges on the first tick only).
The user returned it to once per frame, following olcPixelGameEngine. Code that
integrates with `dt` is unaffected; code that relied on a constant `dt` must not.

The frame sequence is:

1. The engine captures one immutable input snapshot and fires the global actions, which
   take their presses out of it.
2. The frame hook runs `on_update(dt, input)`: its drawing changes the screen's persistent
   pixels. The scene stack's fixed steps follow; the simplex scene's do nothing.
3. Let [`application::on_render()`](../src/neutrino/application.cc) clear the backbuffer.
4. In the simplex scene's `render()`, upload the screen if it changed, and draw it; optional
   Scaler filtering uses the cached presentation stage in section 3.1.1. The engine then
   presents the frame and clears transient input state.

## 3. The screen, pictures, and input

### 3.1 The screen

**Decided with the user 2026-12-26** (Trello P3.15, items 2 to 4). The user's aim: "the
reason for the simplex existence is rapid prototyping. It should be dead simple, like BGI or
old DOS VGA libs." This replaces the decisions of 2026-12-25 and the morning of 2026-12-26
that made the CPU canvas an engine type the program creates and draws itself, a template by
kind (`canvas<image_kind>`), with index tables on indexed canvases.

- **One screen, no canvas object.** A simplex program draws on the screen, the size
  `set_canvas_size()` gives, with the application's member calls (section 3.4). Simplex shows
  the screen every frame by itself. Its pixels persist between frames until the program changes
  them; `clear()` is explicit.
- **The screen is CPU pixels.** It is drawn by lib_sdlpp's `surface_renderer`, which is fast
  for the common formats (a writer for each format, one lock for each call, integer blending,
  row fills). Each frame simplex uploads it if it changed and draws it over the window at
  integer scale, nearest sampled. Pixels can be read back (`get_pixel`, `get_index`).
- **256 colours with the VGA palette by default,** as mode 13h: the screen holds palette
  entries, and the palette is the standard VGA one "like in old good days" unless
  `set_palette()` sets another before startup. `set_true_color()` before startup makes an RGBA
  screen instead.
- **A colour is a `color` or a number 0–255,** an entry of the palette. On a 256-colour
  screen a number is written as it is and a `color` as the nearest palette entry; on a true
  colour screen a number draws the palette's colour, so a program runs the same on both, as
  BGI's `setcolor(4)` is red.
- **The palette changes at runtime** (`set_palette_color`, `cycle_palette`, `fade_palette`).
  On a 256-colour screen the screen's texture shares the palette, so a change recolours the
  screen without uploading its pixels (`render_model.md` §6.2, lib_sdlpp `f70391e`). A fade is
  shown, not stored: the palette as set stays what colours are matched against, what
  `get_palette_color` and `get_pixel` give, and what numbers mean on a true colour screen.
- **The pixel modes are olc's, as plain calls:** `set_blend_mode` (olc's `NORMAL` / `ALPHA`),
  `set_alpha_test` (`MASK`), `set_draw_alpha` (`SetPixelBlend`) and `set_draw_function`
  (`CUSTOM`). Index tables, a palette-entry type and state scopes were judged too much for
  simplex ("overcomplicated") and stay in lib_sdlpp.
- **The engine's GPU drawing is refused in a simplex program.** Inside the program's class the
  members hide the engine's drawing functions of the same names; a qualified call
  (`neutrino::draw_line`, `draw_texture`, `draw_text`) fails at run time inside the program's
  callbacks, saying to use the members.
- **The pixel modes** apply to the shapes, the text and the pictures drawn in a colour. A
  palette entry on a 256-colour screen is written as it is; `clear()` fills as it is.
- **Pictures** are drawn as olcPixelGameEngine's `DrawSprite` (2026-12-26, the user), through
  lib_sdlpp's `blend_surface`: each pixel in its colour under the pixel modes, so a picture's
  alpha shows under the alpha test (olc's MASK) or blend (olc's ALPHA), and under the default
  mode a translucent pixel is written as it is. Its colour key is left out. On 256 colours an
  indexed picture whose palette begins the screen's, as it was at startup or as it is now
  (2026-12-26, the user), keeps its entries through lib_sdlpp's `blend_surface_indices` (only
  the alpha test and the draw function apply to them, the function given the alpha as
  `set_draw_alpha()` scales it), so palette-cycling art keeps cycling when it is drawn after a
  cycle or a `set_palette_color()`; other pictures take the nearest entry. Palettes are
  compared colour and alpha, as SDL's blit compares them. SDL's own blit is not used: SDL
  3.4.22 writes raw RGB332 codes for blended direct-colour blits onto INDEX8 (fixed on SDL
  main, db8e80f6).
- **Geometry:** coordinates are whole pixels (`int`, `point`, `rect`), and a rectangle spans its
  two corners as the engine's `draw_rect` does; a shape's fill covers its outline; drawing
  outside the screen is clipped, and a read outside gives transparent black (`get_pixel`) or
  entry 0 (`get_index`). Coordinates far outside any realistic screen only have to draw without
  hanging or crashing.
- **The engine canvas type** (a CPU picture games could create and draw) is postponed until a
  game needs it.

**The work and its state** (lib_sdlpp first, each step a commit of its own):

1. Defect fixes in `surface_renderer` and in euler's circle and ellipse rasterizers. Done and
   pushed.
2. The performance core. Done and pushed.
3. Every shape blends, and writes each pixel once. Done and pushed (lib_sdlpp `e05a17c`).
4. The pixel modes. Done and pushed 2026-12-26 (lib_sdlpp `55dd579`).
5. Palette textures in lib_sdlpp. Done and pushed 2026-12-26 (lib_sdlpp `f70391e`, `20c4c3b`).
6. The screen and the member calls in simplex, the GPU drawing refused, the starfield on them.
   Done and pushed 2026-12-26 (neutrino `aca0205`; lib_sdlpp `67fdefc`, `7cc2a1a`, `65eaaff`
   for the pictures): two independent reviews, their findings fixed, every mutant killed but
   two equivalent ones, the full Debug suite green.
7. The other programs of section 6, and sampling and blits with flips (`draw_image` draws at
   scale 1, unflipped).

**Open** (to put to the user):

- `fade_palette()` refuses a true colour screen (a choice made in the build, by analogy with
  `get_index()`; not decided). It could instead fade the colours a true colour screen shows.
- An indexed picture whose palette is the screen's but for a transparent entry 0, a common
  DOS layout, goes by colour, so it does not cycle. Whether such art should keep its entries
  is not decided.
- The simplex pop/replace policy: popping the simplex scene ends the program, and replacing it
  runs the replacement (`test/simplex/test_entry_point.cc`). Confirm or change.

#### 3.1.1 Optional Scaler presentation stage

Filtering changes presentation while preserving the logical canvas dimensions,
simulation coordinates, and mouse mapping. It filters the screen, text included, before it is
drawn over the window.

For the first CPU integration, composite canvas pixels over the same black
background used by normal presentation into an opaque scratch surface before
passing them to the current RGB adapter. Preserve the original RGBA canvas for
pixel access and subsequent drawing. This explicit flattening is limited to
presentation; it is not a transparent sprite-resizing implementation.

The presentation path should:

1. Validate the chosen filter factor and backend using Scaler's capabilities, then
   calculate checked output dimensions. Keep the filter's intermediate scale
   separate from the window's display scale; algorithms with fixed factors cannot
   be requested at arbitrary ratios. SDL fits the result into the same logical
   canvas rectangle, with nearest-neighbor sampling for the final presentation.
2. Allocate scratch/output storage and the presentation texture once per required
   size/format. Use Scaler's preallocated-output interface rather than allocating
   a new image every frame.
3. Recompute when the canvas revision, filter parameters, selected backend, or
   intermediate output dimensions change. A window resize only requires rescaling
   if it changes those dimensions.
4. Upload the CPU-filtered result once after recomputation and reuse its texture
   on unchanged frames. The default path needs only the original canvas upload;
   the CPU-filtered path needs only the filtered result upload. A future GPU path
   uploads changed source pixels and generates the result on the GPU.
5. Release scratch textures and GPU filter resources while the renderer/context is still
   valid.

Expose the requested and active algorithm/backend/factor in the comparison demo.
Unsupported requests must yield a clear diagnostic. Use a CPU implementation of
the same filter when available and fallback is allowed; switching to another
filter or ordinary nearest presentation must be an explicit, reported fallback.
Default Simplex startup must not require an OpenGL renderer or any filter.

### 3.2 Pictures

A picture on the screen is an `image` (`sdlpp::surface`): loaded with
[`load_image()`](../include/neutrino/video/image/image_loader.hh), built with an
[`image_builder`](../include/neutrino/video/image/image_builder.hh), or cut from a sheet with
`slice_image` / `slice_grid`. `draw_image()` puts it on the screen pixel by pixel, as
olcPixelGameEngine's `DrawSprite` does, under the pixel modes: its colour key is left out, its
alpha shows under the alpha test or blend, an indexed picture made for the screen's palette
(at startup or now) keeps its entries, and others are matched to the nearest palette entry on
a 256-colour screen (section 3.1). Atlases, sprites and textures are the GPU's, and a
simplex program does not draw them; a prototype that grows into a full application takes them
up then (section 7).

### 3.3 Reuse existing types

Do not introduce a second vector implementation. Proposed convenience names are
aliases to existing types:

```cpp
namespace neutrino::simplex {
    using point = neutrino::point;
    using pointf = neutrino::world_point;
    using rect = neutrino::rect;
    using color = sdlpp::color;
    using button_state = neutrino::button_state;
    namespace colors = sdlpp::colors;
}
```

Use the existing [geometry vocabulary](../include/neutrino/geometry_types.hh)
and Euler facilities where mathematical vectors are needed. A floating drawing
point does not replace the engine's distinct `world_pos`, `world_delta`, and other
[coordinate types](../include/neutrino/coordinates.hh); conversions remain explicit.

### 3.4 Drawing and text API

**Decided with the user 2026-12-26:** the drawing calls are members of
`simplex::application`, as olcPixelGameEngine's `Draw` is, with neutrino's names. This
replaces the decision of 2026-12-25 that a simplex program draws with the engine's free
functions: a member hides the free function of its name inside the program's class, which
was the reason against members then and is what is wanted now, as `draw_line` in a simplex
program means the screen. Like olc's, a helper outside the class needs the application to
draw.

```cpp
// Before startup, beside set_canvas_size(), set_title(), set_scale() ...
void set_palette(const palette& pal);          // the 256 colours; the rest black past its end
void set_true_color(bool on = true);           // an RGBA screen

// The screen. c is a color, or a number 0-255: an entry of the palette.
void clear(c = 0);
void draw_point(int x, int y, c);
color get_pixel(int x, int y) const;           // transparent black outside the screen
std::uint8_t get_index(int x, int y) const;    // a 256-colour screen; 0 outside it
void draw_line(int x1, int y1, int x2, int y2, c);
void draw_rect(int x1, int y1, int x2, int y2, c);       // corners, as the painter's
void draw_rect_fill(int x1, int y1, int x2, int y2, c);
void draw_circle(int x, int y, int radius, c);
void draw_circle_fill(int x, int y, int radius, c);
void draw_triangle(int x1, int y1, int x2, int y2, int x3, int y3, c);
void draw_triangle_fill(int x1, int y1, int x2, int y2, int x3, int y3, c);
void draw_text(int x, int y, std::string_view text, c, int scale = 1);   // the CGA 8x8 font
void draw_image(int x, int y, const image& img);

// The palette at runtime
void set_palette_color(int index, const color& c);
color get_palette_color(int index) const;
void cycle_palette(int first, int last, int steps = 1);
void fade_palette(const color& to, std::uint8_t amount);  // 0: the palette as set; 255: all to

// olc's pixel modes
void set_blend_mode(blend_mode mode);          // NORMAL (none, the default) / ALPHA (blend)
void set_alpha_test(bool on);                  // MASK
void set_draw_alpha(std::uint8_t alpha);       // SetPixelBlend
void set_draw_function(draw_function f);       // CUSTOM: (x, y, drawn, under) -> colour
```

Each shape also takes `point` and `rect` forms, as the painter's do. There is no draw colour
state: each call takes its colour. The drawing calls serve from `on_create()` on, until
`on_destroy()` returns. On a 256-colour screen a number is written exactly, whatever the pixel
modes; the modes apply to colours. `draw_text` decodes UTF-8, shows a code point the CGA font
does not have as `?`, and starts a new line at `\n`.

### 3.5 Input and logical coordinates

Use the existing [`input_snapshot`](../include/neutrino/input/input_snapshot.hh)
passed to `on_update(float dt, const input_snapshot& input)`:

```cpp
input.pressed(sdlpp::scancode::space); // one-frame edge
input.held(sdlpp::scancode::left);
input.mouse(sdlpp::mouse_button::left); // pressed / released / held
input.wheel();
input.pointer().window; // window coordinates
input.pointer().render; // logical canvas coordinates
input.pointer().on_screen;
input.gamepad_button_state(0, sdlpp::gamepad_button::south);
```

The engine samples once per frame. Simplex receives that snapshot by const
reference, in the frame's one update; repeated reads do not consume edges or
query live device state again. The reference is valid during the callback. Copy
the value if it must be retained afterward. Input transients are cleared at frame
completion, after drawing, so press/release and wheel events remain visible for
the whole frame.

The engine maps the live window pointer through
[`to_render_coords()`](../src/neutrino/video/device.cc). Use `input.pointer().render`
directly, then floor when integer pixel indices are needed. Mapping does not clamp. To determine whether the mouse is
inside the canvas, require `pointer().on_screen` and logical coordinates within
`[0, width)` and `[0, height)`. Window presence alone includes letterbox bars.
Coordinates may be negative or exceed the canvas dimensions; examples must check
bounds before painting or selecting cells.

Resizing changes presentation, not canvas dimensions or stored pixels. Test
letterboxing, HiDPI mapping, and small windows; a future minimum-size policy must
allow the canvas to fit at 1x rather than assume an integer scale always exists.

## 4. Smallest useful program

The full starfield is specified in section 6.1.

```cpp
#include <neutrino/simplex/entry_point.hh>

class hello final : public neutrino::simplex::application {
public:
    bool on_update(float, const neutrino::input_snapshot& input) override {
        clear(1);                                  // VGA entry 1: blue
        draw_circle_fill(160, 100, 20, 14);        // yellow
        draw_text(16, 140, "Hello, Simplex!", 15); // white
        return !input.key(neutrino::key::escape).pressed;
    }
};

SIMPLEX_MAIN(hello, 320, 200, "Hello, Simplex!", 3.0f)
```

## 5. Implementation and retirement sequence

### 5.1 Simplex foundation

Placement; the files marked (proposed) do not exist yet:

```text
include/neutrino/simplex/
    application.hh                         # public facade and callbacks
    entry_point.hh                         # SIMPLEX_MAIN
    types.hh                               # (proposed) aliases, no new math implementation
src/neutrino/simplex/
    application.cc                         # the facade
    entry_point.cc                         # SIMPLEX_MAIN's callbacks, on the engine's side
    detail/application_adapter.cc          # lifecycle and the engine application
    detail/simplex_scene.cc                # the one scene: draws the screen
    detail/screen.cc                       # the CPU screen: drawing, palette, upload
tutorials/simplex/
    CMakeLists.txt
    01_stars/                              # the starfield (a first version)
    02_game_of_life/                       # (proposed)
    03_raycaster/                          # (proposed)
    04_sprite_hud/                         # (proposed)
```

1. Inventory SDL++ Simplex consumers, examples, tests, headers, and CMake references;
   record each destination from section 1.1. Start the canvas upload work from the
   fire demo's approach, with explicit error handling and no SDL++ Simplex linkage.
2. Implement the adapter, startup/exit contract, logical resolution, and input.
3. Add the screen, its member calls, the CPU font, and the starfield.
4. Add Game of Life; verify pixel persistence and clipping.
5. Add the raycaster and measure the per-pixel path before optimizing it.
6. Add the pictures and palette program.

Compile the implementation into the existing `neutrino::neutrino` target. Add the
four executables under the existing `NEUTRINO_NEUTRINO_BUILD_EXAMPLES` option,
linked only to `neutrino::neutrino`. The public includes are
`<neutrino/simplex/application.hh>` and `<neutrino/simplex/entry_point.hh>`; neither
spells SDL++. Reuse dependencies already linked by Neutrino; a separate
library target or new dependency-fetching layer is unnecessary for the first version.

SDL++ Simplex had its own library target, with `neutrino::simplex` and
`simplex::simplex` aliases, created when both `SDLPP_WITH_IMAGE` and `SDLPP_WITH_FONT`
were enabled. Neither this Simplex nor the migrated Neutrino components linked those
targets: selected implementation code and tests moved to their Neutrino owners, and
existing Neutrino facilities cover the overlapping capabilities (section 5.3).

Implementation checks should target behavior: pixel persistence and alpha blending,
clipping, a single callback per frame, input edges, upload counts, palette changes without
uploads, the refusal of GPU drawing, and failure cleanup. Exercise normal close, callback
return-false paths, exceptions during creation/rendering, and failure before
`on_create()`. Use a software renderer or dummy video setup for deterministic
checks where supported, plus interactive checks for resizing and HiDPI.

### 5.2 Migrate the remaining capabilities

1. Move the mesh/effect implementation into Neutrino's video layer and extract
   motion sequencing into an independent Neutrino utility, applying section 1.2's
   contracts. These components must work in a regular scene as well as Simplex.
   Simplex adds convenient drawing and construction APIs rather than owning
   another implementation of them.
2. Port useful SDL++ Simplex demonstrations, including fire, animation/deformation,
   collision, and circle physics. Use Neutrino animation and physics for overlapping
   behavior. Preserve distinctive interaction or regression cases from the basic
   paddle example in a migrated example or test. These migration demonstrations
   supplement the four focused programs in section 6.
3. Move WGT decoding into the optional Neutrino asset-loading API, use `lib_bstream`,
   and connect its CPU output to existing atlas construction. Keep a generated
   asset path for the animation demo; test file decoding separately with small,
   reproducible fixtures.
4. Reconcile migrated tests with existing Neutrino coverage and strengthen the
   mesh/effect assertions. Update every consumer found in the initial inventory
   to the replacement APIs and rerun its relevant build and behavior checks.

Compile migrated implementation into `neutrino::neutrino`, without exposing
SDL++ Simplex types in public headers. Shared video and motion components belong outside
`simplex/`; keep Simplex's simple API and runtime integration inside it.
Keep the standard SDL++ wrapper facilities in SDL++; the migration removes its
higher-level SDL++ Simplex module.

### 5.3 Retire SDL++ Simplex

*Done 2026-12-20, ahead of the rule below: the user judged the essentials migrated.*
Nothing outside SDL++ used SDL++ Simplex by then (the Neutrino tree with KE and Luxor, and
the sibling game repositories, were searched); Neutrino's own `neutrino::simplex`
application never included it, though every Neutrino build still compiled its library.
SDL++ lost `include/simplex/`, `src/simplex/`, the `simplex` target with its
`neutrino::simplex` and `simplex::simplex` aliases, `examples/simplex/`,
`test/simplex/test_collide.cc` and `test/video/test_sprite_atlas.cc`, and was built with
`SDLPP_WITH_IMAGE` / `SDLPP_WITH_FONT` both on and both off. Against the inventory:

- **Migrated or replaced:** meshes and effects (`painter/mesh_effects.hh`,
  `draw_mesh.hh`); atlases, frame rectangles and collision masks (`atlas`,
  `image_atlas`, `bitmask`); frame animation (`sprite`, `sprite_instance`); the
  application, primitive wrappers, `dp` and geometry had no consumer left.
- **Retired with it,** recoverable from SDL++ `f7dc342`: the movement queue and easing
  (`animated_sprite::queue_movement`), the WGT loader (`src/simplex/sprite_atlas.cc`), the
  CPU fire buffer that was to become this Simplex's canvas (`examples/simplex/example_fire.cc`),
  and the basic, collision, animation and circle-physics examples.
- **Collision tests:** 21 of SDL++ Simplex's 35 cases have a same-named case in Neutrino's
  physics tests (`test/physics/test_collide.cc`). The other 14 (`intersect_times`, the
  moving-shape `intersects(..., time)`, the line/segment predicates and the coordinate
  bridge) were not ported one by one; Neutrino tests its own `intersect_param`, `sweep`
  and `toi`.

The rule as first written:

Remove SDL++ Simplex only after each inventory entry has a migrated consumer, a covered
replacement, or a documented intentionally retired behavior. Completing the four
initial Simplex programs is an earlier milestone, not the removal criterion.

The final removal includes:

- `include/simplex/` and `src/simplex/`, including generated export-header setup.
- The `simplex` target and its aliases, target links, subdirectory additions, and
  any install/export rules or package references found in the inventory.
- Old SDL++ Simplex example targets and test wiring, after their useful behavior has
  moved into Simplex demonstrations or Neutrino component tests.
- Obsolete includes, namespace references, and usage instructions in active
  consumers and documentation. Historical migration notes may still name SDL++ Simplex.

Validate the retirement with a fresh Neutrino build, the four Simplex programs,
ported demonstrations, and relevant tests. Build SDL++ independently with its
image/font options both enabled and disabled to catch dangling conditional target
references. Check the final source and build graph for active SDL++ Simplex dependencies;
a stale local library or generated header must not hide a missing migration.

### 5.4 Optional Scaler integration

Add the reusable surface/resizing adapter in Neutrino's video layer and the
presentation policy in Simplex. Scaler continues to own the algorithms and
capability definitions. This work follows the baseline examples and is independent
of completing SDL++ Simplex's retirement.

The current Scaler CMake interface exposes `scaler::scaler` and `neutrino::scaler`,
can link OpenGL/GLEW, and fetches GLEW on non-Apple platforms. Before adopting it as
a CPU-only dependency, separate CPU/GPU targets or add explicit backend options
so a CPU-only configure does not fetch or require OpenGL/GLEW. Keep integration
optional and private where the public API permits; use the existing library rather
than copying its headers or algorithms into Simplex.

Start with opaque canvas filtering, then extend Scaler's alpha handling before
offering transparent sprite resizing. Validate pitch/format conversion, supported
scale factors, output-size overflow, cached-frame behavior, resize invalidation,
and cleanup. Reuse Scaler's existing golden-image tests; add adapter/composition
checks instead of duplicating the numerical algorithm tests. When GPU integration
is added, test actual OpenGL interoperation and a non-OpenGL CPU fallback path.
The four baseline programs must continue to build and run with Scaler disabled.

## 6. Four small programs

Each program should have one source file, generate its default content in memory,
show its controls on screen, and exit with Escape or the window close button. Each
has a different purpose; together they serve as acceptance examples for the API.

### 6.1 Starfield: first frame, timing, and persistent pixels

**Rationale.** This is the shortest convincing demonstration of the callback model:
create state once, advance it using seconds, draw pixels, and show embedded text.
It catches accidental fixed-step invocation and makes canvas persistence visible.

**Implementation direction:**

1. Use a 320x240 canvas at 3x scale. Keep about 200 stars as `(x, y, z)` values in a
   vector and seed `std::mt19937` with a fixed value for repeatable comparisons.
2. In `on_create()`, distribute stars around the origin with strictly positive
   depth. Choose a near plane greater than zero and a finite far plane.
3. In `on_update()`, cap the movement delta at 0.05 seconds, subtract `speed * dt`
   from depth, and respawn stars crossing the near plane. Project with
   `screen_x = center_x + focal_length * x / z` and the corresponding Y formula.
   Reject projections outside the canvas before converting to integer coordinates.
4. Normally clear to black and draw each visible star, optionally varying brightness
   with depth. Space pauses motion; R restores the seeded initial state; T toggles
   a trails mode that omits `clear()`.
5. Put controls and frame information in a reserved CPU text strip, clearing just
   that strip in trails mode so changing numbers do not accumulate.

**Acceptance:** motion has comparable speed at different presentation rates;
pause works on a single key edge; trails persist until cleared; resize preserves
the logical image. A long pause must not cause division by zero or extreme pixel
coordinates. Count callbacks against rendered frames during normal operation.

### 6.2 Game of Life: CPU state, input mapping, and discrete simulation

**Rationale.** This exercises frequent CPU reads/writes, a simulation cadence
independent of display cadence, and precise mouse-to-cell mapping. It also shows
why simulation state should remain separate from the displayed image.

**Implementation direction:**

1. Use a 320x240 canvas, reserving the top 16 pixels for controls. A 160x112 board
   then fits below it with 2x2 canvas pixels per cell. Store current and next
   generations in separate byte arrays; render them without using display colors
   as the source of truth.
2. Start with a glider and an oscillator, and use toroidal wrapping at board edges.
   Each step reads only the current array, writes every next cell, and swaps arrays.
3. Accumulate elapsed seconds for a 10 Hz generation rate. Limit catch-up to five
   generations per frame and discard excess whole steps while retaining the
   fractional remainder. Clear the accumulator when changing pause state so
   resuming does not replay paused time.
4. Space pauses; N advances exactly one generation while paused; C clears; R
   randomizes using a reproducible seed. Process these actions once per frame,
   outside the generation loop.
5. While paused, left-drag paints live cells and right-drag erases them. Check
   `input.pointer().on_screen` and the logical canvas/board bounds before
   subtracting the HUD offset and converting to a cell index.
6. Update CPU pixels for changed cells, or redraw the small board after each
   generation. Skip board writes when paused and unchanged. Refresh the HUD only
   when its displayed state changes, allowing an entirely idle frame to skip upload.

**Acceptance:** a block remains stable; a blinker repeats every two generations;
a glider translates correctly, including across an edge. Paused repainting stays
visible. Single-step advances once regardless of frame rate. Clicks in the HUD or
letterbox bars never modify the board, and an unchanged frame needs no canvas upload.

### 6.3 Raycaster: sustained pixel work and measurable costs

**Rationale.** This stresses the CPU raster path and full-canvas upload. It gives a
useful workload for deciding whether drawing overhead or texture transfer needs
optimization, without assuming that an API labeled hardware-accelerated is faster.

**Implementation direction:**

1. Use a 320x200 canvas at 3x scale and a small, enclosed tile map embedded in the
   source. Store player position, heading, and a camera plane perpendicular to the
   view direction. Generate a 64x64 checkerboard wall image as an `sdlpp::surface`.
2. Cast one ray per canvas column with grid DDA. Treat a zero direction component
   as infinite distance to that axis boundary. Bound traversal by the map, reject
   out-of-range accesses, and handle a missing wall without looping forever.
3. Compute perpendicular wall distance to avoid fish-eye distortion, clamp it
   away from zero, and derive the projected wall height. Clip the visible span
   before rasterization while retaining the original projection for texture lookup.
4. Sample the CPU wall image along the span, darken one wall orientation, and
   fill ceiling and floor with simple colors. Start with `draw_point()` for pixels; add
   bulk access only if measurement justifies it and its dirty tracking is defined.
5. Use WASD for movement and arrows for turning. Clamp elapsed simulation time
   and split displacement into sufficiently small collision steps so a stall cannot
   move the player through a wall. Keep map access checked even with enclosing walls.
6. Measure ray traversal/rasterization separately from upload and presentation
   using internal instrumentation. Record renderer backend, resolution, vsync,
   and frame limiter settings; the default 60 FPS cap must not be mistaken for a
   performance limit. Display averaged values instead of rebuilding text per ray.

**Acceptance:** walls remain straight during rotation, texture coordinates remain
valid near a wall, collision prevents leaving the map, and resizing changes only
presentation. Confirm at most one canvas upload per frame. Report measurements
on the tested machine without imposing an unsupported universal FPS target.

### 6.4 Pictures and palette effects: what a 256-colour screen does well

**Rationale.** This shows pictures with transparency on the screen, and the palette tricks of
256-colour games: colour cycling and fades, which recolour the screen without redrawing it.

**Implementation direction:**

1. Use a 320x200 screen at 3x scale, 256 colours. Generate a small picture with an
   `indexed_image_builder` sharing the VGA palette, index 0 its colour key, and a backdrop
   with a band of water in entries the program cycles.
2. Draw the backdrop once in `on_create()`; each frame draw the picture with `draw_image()`
   where the arrow keys move it, after restoring the backdrop under its last place.
3. Cycle the water's entries with `cycle_palette()` at a fixed rate from elapsed time; F fades
   the screen to black and back with `fade_palette()`.
4. Show the controls and the cycling rate with `draw_text()`.
5. Optionally accept an image path through the existing image loaders. An invalid path
   should produce a readable error and clean shutdown, without making assets necessary to
   run.

**Acceptance:** the picture's keyed pixels show the backdrop; the water moves while the rest
of the screen keeps its colours; a fade changes no stored pixel (`get_index` before and after
agree); the screen is uploaded only in frames that drew on it.

### 6.5 Beyond the four: an oldschool intro

Built 2026-12-26 as a showcase tutorial, not an acceptance example:
[`tutorials/simplex/02_intro/intro.cc`](../tutorials/simplex/02_intro/intro.cc), target
`simplex_intro`. A demoscene intro on a 320x200 screen at 3x scale, built on the 256-colour
screen's palette:

- a palette made with `palette_builder` and set before startup;
- a plasma drawn once, as an indexed picture made with that palette, which flows by
  `cycle_palette()` alone;
- copper bars: each row of the top and bottom strips an entry of its own, recoloured each
  frame with `set_palette_color()`, drawing no pixel;
- a sine scroller of 8x8 letters at scale 2 with shadows, the only part drawn each frame:
  its band of the plasma is put back with one `draw_image()`, whose entries are kept;
- `fade_palette()` in from black at the start and out on Escape.

Checked headless with a scratch harness at a fixed 1/60 s a frame: the frames show each
effect, Escape ends the program after the one-second fade, and a frame costs about 4 ms in a
Debug build. Putting the band back with `draw_point()` instead cost about 19 ms.

## 7. Moving a prototype into a full Neutrino application

The migration benefit is shared dependencies, assets, and familiar types. It is
not a one-to-one translation of the frame callback into a scene callback.

- Extract simulation state and algorithms from `on_update()` into ordinary types.
  Move discrete simulation to `base_scene::fixed_update(sim_duration, input_snapshot)`
  and drawing to `render()`. Revisit timing, input edges, and interpolation as needed.
- Reuse CPU surfaces, atlases, existing sprite APIs, colors, and
  geometric types. Use explicit conversions where gameplay adopts strong
  world-space types.
- Preserve a pixel-based effect by keeping a CPU picture and uploading it, or
  deliberately replace it with the engine's GPU drawing/sprite APIs. The screen's member
  calls are not wrappers over [`neutrino::draw_*`](../include/neutrino/video/painter.hh).
- Keep the same Neutrino atlases, sprites and instances.
  Within one running application they use the same services. When moving to a new
  application lifetime, upload the resources again; identifiers and owners from
  the previous run must not be reused. Keep algorithm and source
  image data independent of the runtime resources.
- Keep the migrated Neutrino mesh/effect and motion-sequence components when moving
  to scenes. Their implementations and data contracts are shared; change only the
  Simplex-specific submission and lifecycle integration where necessary.
- Reuse the optional Neutrino-to-Scaler adapter for image resizing in a full
  application. Carry over the filter policy deliberately if the new renderer
  uses a different backend; logical coordinates remain independent of filtering.

After the four examples establish these contracts, add audio conveniences over
the existing [audio API](../include/neutrino/audio/audio.hh) and
[PC speaker](../include/neutrino/audio/pc_speaker.hh), with cached sounds and explicit
shutdown behavior. Evaluate additional rendering features against a concrete
example before expanding the public API.
