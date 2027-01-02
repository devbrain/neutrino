# Painter — implementation guide

The painter is neutrino's only drawing interface. This guide is the reference for building
it: the model, the public contract, the internals and the milestones, each with its meaning
and the reason for it. How the design was reached — alternatives, history, open questions —
is in [`render_model.md`](render_model.md). Where the files live: [`video_module.md`](video_module.md).

## Contents

1. [Model](#1-model)
   - [1.1 The painter in brief](#11-the-painter-in-brief)
   - [1.2 Vocabulary](#12-vocabulary)
   - [1.3 Levels](#13-levels)
2. [Public contract](#2-public-contract)
   - [2.1 Two rules](#21-two-rules)
   - [2.2 What stays as it is](#22-what-stays-as-it-is)
   - [2.3 Defaults](#23-defaults)
   - [2.4 Painter state](#24-painter-state)
   - [2.5 Layers](#25-layers)
   - [2.6 How a scene is drawn](#26-how-a-scene-is-drawn)
   - [2.7 Composite settings](#27-composite-settings)
   - [2.8 Alpha and blend modes](#28-alpha-and-blend-modes)
   - [2.9 The compositor](#29-the-compositor)
   - [2.10 Scenes](#210-scenes)
   - [2.11 The pinned scene](#211-the-pinned-scene)
   - [2.12 Rendering into a texture](#212-rendering-into-a-texture)
   - [2.13 Quads](#213-quads)
   - [2.14 Inspection](#214-inspection)
   - [2.15 Errors](#215-errors)
   - [2.16 Below the painter](#216-below-the-painter)
   - [2.17 Geometry, lines and curves](#217-geometry-lines-and-curves)
   - [2.18 Meshes](#218-meshes)
   - [2.19 Layer effects and transitions](#219-layer-effects-and-transitions)
   - [2.20 Sprites and the camera](#220-sprites-and-the-camera)
3. [Internals](#3-internals)
   - [3.1 Data](#31-data)
   - [3.2 A frame](#32-a-frame)
   - [3.3 Targets and the texture allocator](#33-targets-and-the-texture-allocator)
   - [3.4 The layer stack](#34-the-layer-stack)
   - [3.5 Combining](#35-combining)
   - [3.6 Render state](#36-render-state)
   - [3.7 Backend](#37-backend)
   - [3.8 Cost](#38-cost)
   - [3.9 Device reset](#39-device-reset)
   - [3.10 From today's code](#310-from-todays-code)
4. [Effects](#4-effects)
   - [4.1 Kinds of effect](#41-kinds-of-effect)
   - [4.2 Meshes](#42-meshes)
5. [Milestones](#5-milestones)
6. [References](#6-references)

---

## 1. Model

### 1.1 The painter in brief

- **One interface.** Everything neutrino draws — sprites, tiles, text, lines, curves,
  meshes — goes through the painter; the world, simplex, the demos, the tutorials and the
  games use nothing else. *Why:* order, layers and effects have one place to live.
- **Drawing is immediate.** A draw call renders when it is called; nothing is recorded,
  sorted or replayed. *Why:* SDL 3.4 already merges consecutive draws that share a texture
  and blend mode into one GPU draw call on every hardware backend, so recording would add
  machinery and buy nothing.
- **Layers are textures.** A scene declares its layers ahead of time; each one is a render
  target texture. `push_layer` / `pop_layer` choose where drawing goes. *Why:* a finished
  layer can be moved, faded, rotated or warped as a whole, and the z-order no longer
  depends on the order the code draws in.
- **The compositor combines the layers onto the scene canvas** — by default in declaration order,
  each with its style; a scene can replace it with its own. *Why:* the
  settings cover the common effects; anything else is ordinary drawing code.
- **The scene canvas is the result.** Without layers, drawing goes straight onto it; with
  layers, drawing outside every layer goes to the base layer, the bottom one. A scene's
  scene canvas is what the window shows of that scene.
- **One painter; scenes own their layers and their state.** There is one painter,
  application-wide. Each scene owns its layers, its compositor, its scene canvas, and its
  painter state with its save stack — its scene context — which the painter uses while the
  scene is current: during every call the scene manager makes into it (R48). Drawing with
  no scene current fails. The scene manager draws the scene canvases into the window in stack
  order. *Why
  one:* drawing is immediate and single-threaded and scenes render one after another, so
  only one painter is ever in use (R37).
- **Defaults change nothing; everything is exposed.** Code that draws today keeps working
  unchanged, and every setting is public.

### 1.2 Vocabulary

| Term | Meaning |
|---|---|
| **painter** | the drawing interface, one for the application: the scene context in use; the free functions of `painter.hh` draw with it |
| **scene context** | what a scene draws with and into: its layers, compositor and scene canvas, its painter state and its save stack. Owned by the scene; in use while the scene is current |
| **current scene** | the scene the scene manager is calling into — enter, exit, update, events, render, its compositor, pause, resume, resize. Painter calls act on its context and fail when there is none (R48) |
| **pinned scene** | the one scene in the slot above the stack; push, pop and replace never touch it |
| **layer** | a render target texture a scene declares; drawing goes to it while it is pushed |
| **current layer** | the layer most recently pushed and not yet popped |
| **base layer** | in a scene with layers, the bottom layer, made with the first `declare_layer`: drawing with no layer pushed goes to it |
| **redraw mode** | how a layer or scene canvas is kept: `every_frame` (the default) clears it at its first push in each frame, so it shows only what that frame drew; `on_demand` keeps its contents between frames and shows them in frames that do not draw it. An *on-demand layer* has `on_demand`; an *every-frame layer* the default |
| **scene canvas** | a scene's result; not a layer |
| **layer style** | how a layer is drawn when combined (`layer_style`, `style_of(id)`): blend, opacity, tint, transform, effects |
| **compositor** | the function that draws a scene's layers onto its scene canvas |
| **composition** | what a compositor receives: the layers, their textures, the scene canvases below |
| **combining** | running the compositor, then drawing the scene canvases into the window |
| **painter state** | what every draw call reads: colour, blend mode, line style, clip, view |
| **producer** | anything above the painter that draws: tilemap, sprites, text, primitives, meshes |
| **quad** | a picture from an atlas placed at a position |
| **mesh** | a subdivided textured quad deformed by effects |
| **needs redraw** | an on-demand layer or scene canvas whose texture holds nothing its owner drew — it is new, taken from the pool, resized or reset — so the owner must draw it in full |
| **texture allocator** | the internal owner of every layer target and scene canvas texture: hands them out, takes them back, keeps unused ones for reuse |
| **texture handle** | a layer's or a scene canvas's hold on a texture from the allocator; gives it back when destroyed |
| **pool** | the allocator's unused textures, kept for reuse |
| **layer stack** | the internal owner of one scene's layers: their settings, their targets, the frame's flags and the record of the layer pushes (§3.4) |
| **save stack** | a scene's stack of saved states: one entry per `push_state`, the painter state to restore (§3.1). Layer pushes do not save state (R39) |
| **alpha mode** | what a texture's pixels hold: straight colour, or colour already multiplied by alpha (premultiplied). Targets are premultiplied, other textures straight, unless set otherwise (§2.8, R49) |

"Renderer" means SDL_Renderer (`sdlpp::renderer`), which only the painter's internals see.

### 1.3 Levels

| Level | Concepts | Knows about |
|---|---|---|
| **Game** | hero, gem, laser gun, board rotation | game state; picks what each producer shows |
| **Producers** | tilemap, sprites and animations, text, primitives, meshes and effects | time and appearance; they only issue draw calls |
| **Painter** (public) | the painter, layers, scene canvas, compositor, painter state, draw calls | *what* is drawn and where |
| **Internals** (private) | the texture allocator, combining, render state, backend | *how* it reaches the GPU |

- **The painter knows nothing about animation.** An animation is a producer choosing which
  picture to draw this frame; a tile, a character frame and a glyph are the same thing to
  the painter.
- **`get_renderer()` stays public**, the escape hatch for the rare effect the engine cannot
  provide (R1 amended 2026-12-20); everything else SDL_Renderer can do is reachable through
  the painter. **`get_window()` is internal** (RM12): a game changes the window through
  `window.hh` and the pointer through `input/mouse_pointer.hh`. Tests link
  `neutrino_objects` and include an internal header.

---

## 2. Public contract

### 2.1 Two rules

1. **It works out of the box.** Code that draws today draws unchanged with the defaults;
   nothing is ported.
2. **Everything is exposed.** Every setting the painter has is public, and its default is
   today's behaviour.

The contract comes in three tiers: what stays as it is (§2.2), layers (§2.5–§2.9), and the
nuts and bolts — full state, inspection, rendering into a texture (§2.4, §2.12, §2.14).

### 2.2 What stays as it is

| Today | Contract |
|---|---|
| `painter.hh` free functions, all overloads (`int` and `render_pos`), and their names | same signatures and meaning; they draw with the painter |
| `set_draw_color` / `set_draw_blend_mode` / `set_line_style` and their getters | same calls; the values are the painter's state (§2.4) |
| `texture::create`, `from_image`, `adopt` | unchanged; what they make belongs to the caller, not to the texture allocator (§3.3); `adopt` rejects a texture made on another renderer |
| `texture::bind()`, `renderer_target_scope` (was `target_scope`), `compose()`, `draw_texture`, `draw_texture_quad` | unchanged but for the scope's name; inside a layer, `bind()` redirects drawing into the texture, and the layer is current again when the scope ends |
| `capture_frame()` | replaced by `screenshot()`: every visible scene, drawn again into a texture of the window's size, read back opaque (R46) |
| `render_size()`, `pixel_snap`, `draw_failure_count()` | unchanged |
| `base_scene::render()` | draws onto the scene canvas, which is drawn into the window |
| simplex | its screen is CPU pixels (2026-12-26), uploaded to a texture of its own that the simplex scene copies onto its scene canvas; simplex programs have no layers (R47) and the painter refuses their calls (`NEUTRINO_SIMPLEX_DESIGN.md` §3.1) |

### 2.3 Defaults

| Setting | Default | Why it matches today |
|---|---|---|
| scene context in use | the current scene's: during every call the scene manager makes into it. None outside scenes, where painter calls fail (R48) | every game runs inside a scene; engine tests run inside the harness's |
| layers | none: drawing goes onto the scene canvas | one picture per scene |
| scene canvas | the pixel size and logical presentation of the target it is drawn into (R42), cleared every frame | drawing onto it lands on the same pixels as drawing into the window |
| scene canvas blend | `none` for a scene with `hides_below`, `blend` otherwise — and `blend` for every scene in a transparent window; set when the scene is pushed, before `on_enter()` | a full-screen scene is a plain copy, pixel-identical; an overlay shows the scenes below; a transparent window stays opaque where nothing was drawn |
| compositor | `default_compositor` | — |
| painter state | opaque black, blend `blend`, solid lines, no clip; each scene's own, kept from its creation on (R48, R49) | — |
| view | identity: screen space | — |
| filtering | nearest | pixel art |

Six things change underneath, all intended:

- **Each scene has its own draw state** (R48). A colour set by one scene no longer leaks
  into another, from its `render()` or from anywhere else.
- **Drawing outside a scene fails** (R48): in `ready()`, `teardown()` or a scene's
  constructor. Nothing in the games, demos or tutorials draws there. A simplex program's
  callbacks run with no scene current, and a painter call there fails saying the program
  draws on its screen with the application's members (2026-12-26).
- **The default blend is `blend`, and it applies to textures too** (R49). Translucent
  primitives drawn with the default now blend instead of overwriting, and a texture made
  with `compose()` keeps light translucent edges when it is drawn again. Opaque drawing is
  unchanged.
- **Overlay scenes may differ by ±1 on semi-transparent pixels**, because they pass through
  a canvas. Full-screen scenes are identical.
- **An overlay that draws translucent colour with blend `none`** shows it blended over the
  scenes below instead of overwriting them. Drawn into the window, `none`
  replaced the pixels: `(0, 0, 255, 128)` over red came out solid blue. On the overlay's
  own scene canvas the alpha is kept, and the copy blends it: `(127, 0, 255)`. Full-screen
  scenes do not change, because the window under them is black. An overlay that wants to
  cover the scenes below draws opaque colour.
- **Each visible scene costs one copy into the window**, except the bottom full-screen
  scene when its scene canvas would only copy it: it draws straight into the window, as today
  (R44).

### 2.4 Painter state

```cpp
struct painter_state {                       // everything a draw call reads
    color               draw_color;          // set_draw_color; opaque black
    blend_mode          blend{blend_mode::blend}; // set_draw_blend_mode; every draw, textures too (R49)
    line_style          line;                // set_line_style
    std::optional<rect> clip;                // nothing outside it is drawn
    std::optional<camera> camera;            // set_camera; what world_pos draws go through (§2.20, RM2)
};

[[nodiscard]] painter_state get_painter_state();          // a copy: inspect it, or change it and push it
void push_state();                                         // save
void push_state(const painter_state& s);                   // save, then replace with s
void pop_state();
[[nodiscard]] painter_state_scope scoped_state();          // push_state() now, pop_state() at scope end
[[nodiscard]] painter_state_scope scoped_state(const painter_state& s);
WITH_STATE() { ... }                                       // scoped_state() for the block (R52)
WITH_STATE(s) { ... }                                      // scoped_state(s) for the block
```

All of these are free functions, as `set_draw_color` is. They act on the current scene's
state.

- **Each scene owns its painter state and its save stack** (R48). A scene is current
  during every call the scene manager makes into it: `on_enter` / `on_exit`,
  `fixed_update`, events, `render()`, its compositor, pause and resume, resize. A new
  scene starts from the defaults, and what it sets stays until it changes it, across its
  frames and its calls. *Why:* a scene is a part of the game — the main menu, a level —
  and its drawing is its own. A colour set in one scene never reaches another, wherever
  it was set, and switching scenes copies nothing.
- **Painter calls need a scene** (R48). A draw or a state function with no scene current
  — in `ready()`, `teardown()`, a scene's constructor — fails ENFORCE: every game runs
  inside a scene, so drawing outside one has no meaning. Bake in `on_enter` or later.
  `texture::create`, `fill()`, `bind()`, `compose()` and `to_image()` work anywhere; a
  bake outside a scene fails at its first draw.
- **Every draw call sets the SDL state it uses, at the call** (R48): a primitive its colour
  and blend, `draw_line` its line style too, a textured draw the blend in the form its
  source needs (§2.8). Nothing depends on what an earlier call left in SDL_Renderer, and
  state set straight on the renderer through `native()` does not reach neutrino's draws.
  The clip is put on each target as it is bound.
- **`push_state` saves the state and `pop_state` restores it.** *Why:* a helper that
  changes the colour cannot leave it changed for its caller. `scoped_state` pops with
  RAII, so an exception cannot leave a save behind. Each call into a scene pops what it
  pushes: one that ends with a push left fails ENFORCE, after the push is undone.
- **A line style's lengths are at least one pixel.** `set_line_style`, and `push_state` /
  `scoped_state` given a state, fail ENFORCE when a length the style's pattern uses — a
  dash and a gap, or the dot spacing — is not finite or is less than one pixel; nothing
  is set or pushed then. *Why:* a pattern is drawn a dash or a dot at a time, and a
  length near zero would never end (§2.17).
- **A line style's offset** (decided with the user 2026-12-20) is how far into its pattern
  a line starts, in pixels, modulo the period, negative too: raising it moves the dashes or
  dots toward the line's start, so marching ants change it every frame. A dashed or dotted
  style's offset is finite, or setting it fails ENFORCE as a bad length does. sdlpp's
  `line_style` has the same field, so one-pixel lines shift as wide ones do.
- **A dash of n pixels lights n, and a gap of n leaves n dark,** on one-pixel lines as on
  wide ones (§2.17): the pattern is laid from the outer edge of the first pixel to the
  outer edge of the last. Until 2026-12-20 sdlpp drew a one-pixel dash one pixel long and
  its gap one short (fixed upstream, sdlpp `for_each_pixel_dash`).
- **A layer push does not touch the state** (R39): the state says how to draw, a layer
  where. A helper that pushes a layer and wants its colour changes undone wraps them in
  `scoped_state()` too.
- **`push_state()` saves and changes nothing; `push_state(s)` saves and replaces the
  whole state with `s`.** The first is the common case — save, change a field or two,
  draw, restore — as `SaveDC`, `cairo_save`, Canvas 2D's `save()` and Processing's
  `push()` are. The second gives a helper a known state whatever its caller set:
  `scoped_state(painter_state{})` draws with the defaults.
- **There is no `set_painter_state`.** Replacing the whole state with nothing to restore
  is what the save stack exists to prevent; the setters (`set_draw_color` and the others)
  change single fields, and `push_state(s)` replaces it all.
- **State pushes and layer pushes are independent.** Each restores only its own — the
  state, or the target — so a `pop_state` between a `push_layer` and its `pop_layer`
  leaves both right.
- **`clip`** limits drawing to a rectangle. *Why:* UI panels, and Nuklear, which draws with
  scissor rects. It belongs to the painter, not to a target: SDL keeps one per target, so
  the painter applies its clip to whichever target is bound — after a layer push or pop,
  or a `texture::bind()`, too. A clip set straight on the renderer, by a UI backend, is
  kept while the painter has none (R39, amended).
- **`blend_mode` is neutrino's own enum** (`video/blend_mode.hh`): none, blend, add, mul and
  mod — the operation. The form SDL uses, straight or premultiplied, follows from what is
  drawn (§2.8, R49). Its values are neutrino's; the engine maps them to SDL's in one
  internal header (`video/sdl/blend_mode_sdl.hh`), so nothing else relies on SDL's numbers
  (R34). One choice per draw, not flags.
- **Custom blends are deferred** until a game needs one (R48). `blend_mode`'s underlying
  type leaves room for them (R26); the software renderer, which the tests use, supports
  none.

### 2.5 Layers

```cpp
enum class redraw_mode : std::uint8_t {
    every_frame,                             // cleared at its first push in each frame (default)
    on_demand,                               // kept between frames; its owner redraws it (below)
};

struct layer_settings {                      // every field has a default
    std::optional<dim> size;                 // default: the target's pixel size (R42)
    redraw_mode        redraw{redraw_mode::every_frame};
    layer_style        style{};              // how it is drawn when combined (§2.7)
};

// base_scene members, protected: the scene's own layers
layer_id declare_layer(const layer_settings& = {});
layer_style& style_of(layer_id);                    // live: change it any time (§2.7)

// free functions on the painter: during the scene's render()
void push_layer(layer_id);
void pop_layer();
[[nodiscard]] layer_scope scoped_layer(layer_id);   // pushes now, pops at the end of the scope
WITH_LAYER(lid) { ... }                             // scoped_layer(lid) for the block (R52)
void clear();                                       // what draws land on now, to its clear colour
void clear(const color&);                           // ... to that colour, every pixel, alpha too
[[nodiscard]] bool needs_redraw(layer_id);
```

*Why the split:* a scene declares its layers in its constructor, before it is ever
rendered, so declaring belongs to the scene. Everything else happens while the scene is
rendered and goes through the painter, so a helper given a `layer_id` can push it without
holding the scene. The id carries its layer stack's serial, so a layer of a scene that is
not being rendered is rejected.

**Declaring.** A scene declares its layers, normally in its constructor. `declare_layer`
appends to the scene's ordered list; that order is the default z-order.
Declaring creates no texture: a layer takes its target at its first push (§3.4).
*Why ahead of time:* the game knows its layers, and a fixed list makes the z-order a
property of the scene instead of the call order.

**The base layer.** The first `declare_layer` also makes the scene's base layer, before
the declared one: it is always the bottom of the default z-order.

- **Drawing with no layer pushed goes to it.** It is current at the start of every frame,
  under every push.
- **It is internal** (R45): at the scene's size, redrawn every frame, and drawn as it is —
  it has no style, and `style_of` refuses it. Drawing that must move or fade goes on a
  declared layer. A compositor of the scene's own reaches it as `layers().front()` and
  may draw it anywhere, twice, or not at all.
- **It is pushed every frame,** so it is cleared at the start of each frame and always
  combined.
- **Pushing it** makes it current again over the layers pushed above it. It cannot be
  popped: `pop_layer` with only the base layer current is `pop_layer` with nothing pushed.
- *Why:* declaring a layer only adds one. A scene that declares a HUD keeps its other
  drawing as it is, and adopts layers one at a time. *Why a layer and not the scene canvas:* the
  scene canvas belongs to the compositor, and content drawn outside every layer can still be
  moved or faded as a whole.
- *Cost:* a scene with layers pays for its base layer — one clear a frame — whether it
  draws on it or not. With the default compositor its texture is the scene canvas, so it adds
  no combine (R41, §3.8).

**Pushing.**

- `push_layer(id)` makes the layer current; `pop_layer()` makes the previous one current.
  Neither touches the painter state (R39). `scoped_layer` does both with RAII, so an
  exception cannot leave a layer pushed.
- **The first push of a layer in a frame clears it**, unless it is redrawn on demand.
  Pushing it again later in the frame continues drawing on it.
- **Pushes nest:** a helper may push the HUD while the world is current. Nesting changes
  which target is current, never the order.
- **Pushing never changes the z-order.** *Why:* code may draw the HUD before the world, and
  the HUD is still on top.
- **Once a scene has declared layers, drawing goes only to layers**: with none pushed, to
  the base layer (above). *Why:* the scene canvas then belongs to the compositor.
- **One push per layer per frame** is the rule of thumb: every switch of target flushes
  SDL's queue (§3.7).

**Order.**

| Between | Order |
|---|---|
| layers | the compositor's; by default declaration order |
| draws within a layer | call order — the painter's algorithm; in 2D nearly everything is blended, so back to front is required |
| draws by depth | the game's own sort, before it draws (§2.20); there is no sprite batch |

**`redraw`** decides what a layer holds in a frame that does not draw it:

| | `every_frame` (default) | `on_demand` |
|---|---|---|
| first push in a frame | clears the layer | keeps last frame's contents; draws add to them |
| a frame that does not push it | not combined: shows nothing | combined with its old contents |
| emptied by | every frame | `clear()` only |

Uses of `on_demand`: a HUD redrawn only when the score changes; a background drawn once;
accumulation effects such as trails. *Why an enum, not a `retained` flag* (the name until
2026-11-16): "retained" reads as retained-mode drawing — a recorded scene replayed every
frame — which the painter is not (§1.1); and an enum has room for another policy, such as
clearing once. Caveats:

- **It can need drawing in full again**: `needs_redraw(id)` says when (below).
- **It holds its texture every frame**, drawn or not.
- **A camera layer is rarely redrawn on demand**: once the camera moves, the old contents
  are stale.

**`needs_redraw(id)`** says that an on-demand layer holds nothing its owner drew, so the
owner must draw all of it:

```cpp
if (m_score_changed || needs_redraw(m_hud)) {
    auto s = scoped_layer(m_hud);
    clear();
    draw_score();
}
```

- **It is true** in the layer's first frame, after a resize if the layer follows the
  scene's size, and after SDL resets the render targets or the device (§3.9).
- **A layer that needs a redraw holds only its clear colour**: transparent, or white for
  `mod`. Until it is pushed it is not combined, so an owner that does not draw it shows
  nothing — never stale pixels, and never another scene's.
- **It turns false at the end of a frame that pushed the layer**, so it gives one answer
  for the whole frame. *Why not at `pop_layer`:* two helpers that each draw part of the
  layer must both redraw; marked at the first one's pop, the second would see `false`,
  take its part to be still there, and leave it missing.
- **Redraw everything when it is true.** A partial update on such a layer leaves the rest
  empty.
- **It never changes during a frame.** SDL reports resets as events
  (`SDL_main_callbacks.c:32` does not dispatch them immediately), and events are handled
  between frames.
- **For an every-frame layer it is always false**: such a layer keeps nothing, and
  its owner draws it every frame anyway.

**`clear()`** clears what the scene's draws land on now: a texture it bound in `render()`
(`texture::bind()`, `WITH_TARGET`, `compose()`) to transparent; otherwise the current
layer — the base layer when none is pushed, the scene canvas in a scene without layers — to
transparent, a `mod` layer to opaque white (§2.8); a scene drawing straight into the target
(R44), that target to black. A layer or a scene canvas whose texture could not be made has nothing
to clear. **`clear(c)`** clears the same target to `c` (P3.1, 2026-12-21): just a clear —
every pixel takes `c`, its alpha too, with no blending, tint, clip or layer effect, so a
`mod` layer holds `c` too. A target texture holds `c` premultiplied, as it holds any colour
(R49); `WITH_TARGET(tex, c)` and `texture::bind(c)` clear so too. Like every painter call
they need a scene current (R48); outside a scene's `render()` they clear the target bound
now, `clear()` to transparent. A simplex program clears its screen with the application's
`clear()`.

**`size`** gives a layer its own resolution; it is scaled to the scene canvas when combined.

### 2.6 How a scene is drawn

A scene is a logical part of the game — brix's main menu, play scene, game-over scene —
and its flags say how it relates to the scenes below (§2.10). Everything visual about it —
fades, shakes, a picture kept between frames — is done with its layers (R45). The game
sees no scene canvas and sets nothing about how its scene is drawn:

- **Each scene's picture is copied over the scenes below as it is**, 1:1, with the blend
  its flags give: `none` with `hides_below` (a plain copy), `blend` without (an overlay
  shows what is below), and `blend` for every scene in a transparent window. The flags are
  the only source; nothing else can change it.
- **Without declared layers, drawing goes straight onto the scene's picture**, as today;
  there is nothing to combine and the compositor is not called. The bottom full-screen
  scene draws straight into the window (R44).
- **With declared layers, the picture belongs to the compositor**, which draws the layers
  onto it after `render()` (§2.9). Drawing with no layer pushed goes to the base layer.
- **To fade, shake or turn a scene**, the scene does it to its own layers:
  `style_of(m_menu).opacity = t`.
- **To keep a picture between frames**, a scene declares an on-demand layer and
  draws into it; `needs_redraw(id)` says when to draw it in full.

Internally the picture is the scene canvas (`detail::scene_canvas`, §3.1): at the pixel size
and logical presentation of the target it is drawn into (R42), its texture taken when
something is drawn onto it (R41). A scene hidden under one with `hides_below` gives the
textures of its every-frame scene canvas and layers back to the pool, and takes them again when
it is next drawn.

| Concept | Job |
|---|---|
| `declare_layer` | which layers exist, and their default order |
| `push_layer` / `pop_layer` | where draw calls go now |
| `style_of(id)` | how a layer looks when combined: live |
| compositor | how the layers become the scene's picture: the final z-order |

### 2.7 Layer style

```cpp
struct layer_style {
    blend_mode blend{blend_mode::blend};   // none, blend, add, mul, mod (§2.8)
    float      opacity{1.0f};
    color      tint{colors::white};        // fade to black, damage flash, night
    render_delta offset{};                 // screen shake; render units, fractions too
    layer_scale scale{1.0f};               // per axis; one float scales both
    float      rotation_degrees{0.0f};
    std::optional<render_delta> pivot;     // centre of scale and rotation; unset: the middle
    flip_mode  flip{};                     // flip_mode.hh; diagonal: refused (R35)
    std::optional<rect> source;            // only part of it: render units, or its pixels; inside it
    std::optional<render_rect> destination; // where it lands, in render units; unset: in place
    std::vector<mesh_effect> effects;      // ordered: rotate_3d, wave, perspective… (§2.19)
    std::optional<grid_size> grid;         // the effects' grid; unset: sized from the layer
};

style_of(m_world).offset  = m_shake.offset();
style_of(m_hud).opacity   = m_fade.value();
style_of(m_board).effects = {rotate_3d{.yaw = m_angle}};
```

- **Coordinate types follow docs/coordinates.md (R40):** `offset` and `pivot` are
  `render_delta`s and `destination` a `render_rect` (done 2026-12-20): a layer is placed,
  moved and animated by fractions of a render unit, which a scaled presentation makes
  whole pixels. They are finite, or the frame fails ENFORCE as a bad rotation does. An
  integer rectangle enters with `to_render_rect(rect)` (decided with the user 2026-12-20),
  for destinations built from the rows and scroll amounts that also pick the `source`.
  `source` is still a `rect`: R40 makes it a `render_rect` for a layer that mirrors the
  scene canvas and a texel rectangle for a layer with its own `size`, which waits for a texel
  type.
- **Named for what it is** (R45): how a layer looks when combined — `layer_style`, read
  and changed through `style_of(id)`, first given as `layer_settings::style`. Was
  `layer_composite_settings` and `composite(id)`.
- **Live:** change it at any time — in `fixed_update()`, in `render()` — and the
  compositor reads it when it runs. Animating it each frame on the scene's clock is how
  layer effects move.
- **Flat transforms** draw the layer as one quad (R43). The rectangle it is drawn onto is
  `destination`, or, unset, the layer in place: a layer that mirrors the scene canvas lands on
  the same pixels, a layer with its own `size` is stretched over the render area (not the
  letterbox bars). A `source` part stays where it was, or is stretched onto `destination`;
  without a `source`, a layer that mirrors the scene canvas gives `destination` its picture, the
  render area, not the bars, as far as the target holds it (an overscan, or an integer
  scale on a smaller target, cuts some off).
  Then the layer is flipped, scaled and rotated about the pivot (unset: the rectangle's
  centre), and moved by the offset. A scale of 0 hides it.
- **Brix's plasma** (render_model.md §7.1) as a layer: one texel per 4×4 cell,
  `declare_layer({.size = {w / 4, h / 4}, .style = {.destination = board}})`, with
  `board` rounded down to whole cells.
- **Effects** draw the layer through a subdivided mesh (§4.2).
- **Layers only.** A scene's picture has no style: it is copied as it is, with the blend
  its flags give (§2.6, R45).

### 2.8 Alpha and blend modes

Layer targets and scene canvases are ARGB8888, cleared to transparent, so wherever nothing was
drawn, what is below shows through. Blended drawing into a transparent target leaves
premultiplied colour in it (colour × alpha), so each layer is combined with the
premultiplied form of its blend:

| `blend` | Combined with | Cleared to | Use |
|---|---|---|---|
| `none` | `none` | transparent | a layer that covers everything: a plain copy, the cheapest. On a scene canvas: an opaque scene |
| `blend` (default) | `blend_premultiplied` | transparent | normal layers |
| `add` | `add_premultiplied` | transparent | glow, light, fire |
| `mul` | `mul` | transparent | darkness, shadows. `src × dst + dst × (1 − srcA)` is already right for premultiplied content; a transparent pixel leaves what is below unchanged |
| `mod` | `mod`; `mul` below full opacity | opaque white | tinting everything below. `src × dst` ignores alpha, so a transparent pixel would turn what is below black, and it cannot fade: below full opacity the layer is drawn with `mul`, which for its opaque pixels gives `dst × (1 − o + c × o)`, the tint faded by the opacity `o` |

- **Opacity scales colour as well as alpha.** In the premultiplied modes SDL's alpha
  modulation scales only alpha, so colour is modulated by `tint × opacity`. A `mod` layer
  below full opacity is drawn with `mul` (table), where the same modulation fades it.
- **`none` is opaque by contract:** pixels a `none` layer does not cover come out black.
- **A layer is isolated.** `mul` or `mod` draws inside a layer see only that layer; a
  darkness overlay is a layer whose blend is `mul`.
- **A scene's layers are combined onto its own scene canvas**, not onto the scenes below. To dim
  the game under a pause menu, the pause scene draws a translucent black rectangle first.
- **±1 on semi-transparent pixels** compared with drawing straight into the window; opaque
  pixels are identical.

**Textured draws** (R49). The painter's blend is the only one: sprites, text, quads,
meshes and `draw_texture` take it from the painter state, as primitives do, and a texture
keeps no blend of its own. What a texture holds is the texture's own business: its
`alpha_mode`, straight or premultiplied. The engine picks SDL's form from the two:

| Painter's blend | Straight source (primitives, images, atlases) | Premultiplied source (targets) |
|---|---|---|
| `none` | none | none |
| `blend` | blend | blend_premultiplied |
| `add` | add | add_premultiplied |
| `mul` | mul | mul (already right for premultiplied content, above) |
| `mod` | mod | mod |

- **Target textures are premultiplied; fixed and streaming textures are straight**, by
  default. A target starts transparent and is drawn into with `blend` or `add`, which
  leaves premultiplied colour in it — additive light included, whose alpha stays 0 while
  its colour grows. `adopt()` follows the access it reads. Layers and scene canvases are
  targets, so a layer texture a game draws itself is drawn right.
- **`texture::set_alpha_mode()` says otherwise** when the default is wrong: a target drawn
  into with `none` and translucent colour, images exported premultiplied, a streaming
  texture written premultiplied, an adopted texture of unknown origin. It describes the
  pixels, so it can change when they do.
- **Primitives are straight:** their colour is the one given.
- **`to_image()` returns straight colour.** A premultiplied texture's pixels are divided by
  their alpha, so every `image` is straight and `from_image(t.to_image())` draws as `t`
  does, within rounding at very low alpha. `screenshot()` is unaffected: its texture stands
  in for the window, which holds colour as it is drawn, so it is straight, and a translucent
  colour copied with `none` comes back as the window shows it, not divided by its alpha.
- **Tint on a premultiplied source scales colour as well as alpha** (§2.13), as layer
  opacity does above.
- **`mod` ignores alpha in both forms**, so a transparent pixel acts on what is below; a
  `mod` layer is cleared to opaque white (table above).

### 2.9 The compositor

```cpp
using compositor = std::function<void(composition&)>;

// base_scene members
void set_compositor(compositor);
[[nodiscard]] const compositor& get_compositor() const;

void default_compositor(composition& c) {
    for (const layer_id id : c.layers()) {    // declaration order
        if (c.has_content(id)) {              // pushed this frame, or on demand and not needing a redraw
            c.draw_layer(id);                 // onto the scene canvas, with its style
        }
    }
}
```

Every scene starts with `default_compositor`. It is a public function: a compositor of
the game's own can call it as a building block, and `set_compositor(default_compositor)`
puts it back.

| `composition` call | Does |
|---|---|
| `layers()` | the base layer, then the declared layers, in declaration order |
| `has_content(id)` | pushed this frame, or on demand and not needing a redraw |
| `draw_layer(id)` | draws the layer onto the scene canvas with its style |
| `draw_layer(id, settings)` | draws it with other settings: a second copy, a part, another blend |
| `draw_layers(first, last)` | `draw_layer(id)` for each layer with content from `first` to `last` |
| `texture(id)` | a layer's texture, for `draw_texture`, `draw_mesh` or quads with source rects |
| `below()` | the scene canvases of the visible scenes below, bottom to top, read-only (§2.10) |

- **The free functions draw onto the scene canvas** while a compositor runs: a vignette, a melt,
  a debug overlay.
- **Pushing a layer inside a compositor is an error**: the layers are finished.
- **A layer the compositor does not draw is not shown** — debug views for free.
- **When it runs** (R43): right after the scene's `render()`, onto the scene canvas, cleared
  unless it is redrawn on demand; then the layers pushed this frame and the scene canvas are
  marked drawn. Each scene is combined before the scene above it renders, so `below()` is
  ready. The compositor starts with the default painter state, whatever `render()` left. A
  compositor that throws is treated like a `render()` that throws: the application ends
  (R57).
- **`draw_layer` draws in the scene canvas's pixels**, with the presentation and the clip off,
  so a layer that mirrors the scene canvas is copied exactly; the clip does not apply to it.
- **`below()`** is the scene canvases of the visible scenes below, bottom to top, without those
  with nothing drawn: `std::span<const texture* const>`, valid during the call.
- `set_compositor` fails on an empty compositor, and inside the scene's own compositor.

```cpp
// a water reflection: the world drawn a second time, mirrored and faded, under the HUD
set_compositor([&](composition& c) {
    c.draw_layers(sky, world);
    c.draw_layer(world, {.opacity = 0.3f, .offset = {0, water_y}, .flip = flip_mode::vertical});
    c.draw_layer(hud);
});
```

**Wrapping.** A compositor can wrap the current one without knowing how the game
composes its frame:

```cpp
const compositor scene = get_compositor();
set_compositor([scene](composition& c) {
    scene(c);           // the frame, composed as the game composes it
    draw_vignette();    // something over all of it
});
```

A transition is not drawn this way: the engine draws it over the new scene itself (§2.19),
and a scene's compositor stays the game's.

*Why two levels:* settings cover screen shake, fades, brix's board rotation and night
overlays without code; a compositor covers the rest — a layer drawn twice, an overlay
between layers, a transition, split screen — without inventing an effects language.

### 2.10 Scenes

```cpp
class play_scene : public neutrino::base_scene {
    const layer_id m_world = declare_layer();
    const layer_id m_hud   = declare_layer({.redraw = redraw_mode::on_demand});

    void render() override {
        {
            auto s = scoped_layer(m_world);
            m_map.draw();
            m_batch.flush();
        }
        if (m_score_changed || needs_redraw(m_hud)) {
            auto s = scoped_layer(m_hud);
            clear();
            draw_text({4, 4}, m_score_text, m_font);
        }
    }
};
```

- **Every scene owns a scene context:** its layers, its compositor, its scene canvas, its
  painter state and its save stack. The painter uses it while the scene is current
  (R48), so the free functions draw into the scene's layers and scene canvas, with the scene's
  state. *Why per
  scene:* a menu, gameplay and a loading screen need different layers, and the scene's
  lifetime manages their textures. *Why not a painter per scene:* only one scene draws at
  a time (R37).
- **A frame:** the scene manager walks the visible scenes bottom to top, from the topmost
  one with `hides_below`. For each it makes the scene current, calls `render()`, and, if the scene declared layers, runs its
  compositor; the pinned scene comes last (§2.11). Then the scene canvases are drawn into the
  window in that order, each as it is, with the blend its flags give.
- **Overlays** are scenes whose scene canvas is blended over the scenes below.
- **Layers are private to their scene.** Pushing another scene's layer is an error. A
  compositor reads other scenes only through `below()`: their scene canvases, never their
  layers. A pause menu that wants the game blurred or warped draws those scene canvases itself,
  as its own bottom content.
- **Transitions** (§2.19, R61) draw over the new scene with the window's last frame before
  the change, drawn again into a texture of its own. The old scene exits at once.
- **Simplex is a scene.** `application_adapter::create_initial_scene()` installs a
  `simplex_scene`. Its persistent picture is an engine canvas (indexed, or RGBA for true
  colour), drawn on in `on_create` and in every frame's `on_update`; the scene's `render()`
  presents it over its target with `none`. Simplex programs have no layers (R47).
- **A scene rendered outside the scene manager** — a test calling `scene.render()`
  directly — has no scene current, so its first draw fails ENFORCE (R48). Engine tests
  run inside the harness's scene; a game's test pushes its scene, runs a frame and takes
  `screenshot()` (R46).

### 2.11 The pinned scene

```cpp
void pin_scene(std::unique_ptr<base_scene> scene);   // replaces the pinned scene, if any
void unpin_scene();                                  // exits and destroys it; none pinned: no-op
```

One slot above the stack, for what outlives the scenes below it: an FPS counter, a debug
console.

- **Both are queued** like `push_scene`. `pin_scene` gives a previously pinned scene
  `on_exit` and the new one `on_enter`; `unpin_scene` gives it `on_exit`.
- **`push_scene`, `pop_scene` and `replace_scene` never touch it**; they act on the stack
  below it. *Why a slot:* a scene meant to stay above everything is not covered by the next
  push, and needs no ids or ordering rules to remove.
- **Otherwise it is the topmost scene**, with all its flags: `hides_below` hides the whole
  stack, `pauses_below` pauses it, and its scene canvas's default blend follows `hides_below`. An
  FPS counter overrides `flags()` like any overlay.
- **Resize notices** go to the top stack scene and to the pinned scene; a scene that becomes
  the top of the stack is sized even with a pinned scene above it.
- **With nothing below it**, `pop_scene` and `replace_scene` are errors (§2.15).
- **A failed `on_enter` rolls the pin back:** the scene gets `on_exit` and is dropped, a stack
  it paused is resumed, and nothing stays pinned.
- **At shutdown** `finish()` exits it before the stack and clears the slot.
- **One slot:** a console that also shows the FPS, or one debug scene hosting both.

**A scene's flags are fixed while it is on the stack** (R55). The scene manager reads
`flags()` when the scene enters the stack (push, replace, pin) and keeps that value; a
scene whose `flags()` later returns something else fails ENFORCE at the manager's next
read. A scene that needs other flags is another scene.

**Pausing follows changes of state** (R29). After every change of the stack or of the
slot, the scene manager works out which scenes are updated: a scene gets `on_pause` when it
stops being updated and `on_resume` when it starts again. *Why:* scenes are pushed and
popped underneath a pinned scene that pauses, so "the scene directly below" is not stable;
state changes are balanced by construction. Under a pause menu, a busy spinner and the game
below it both get `on_pause`.

- The scenes a push, replace or pin stops are told before the new scene's `on_enter`, those
  a pop or unpin starts again after the old scene's `on_exit`; `on_pause` goes from the top
  down, `on_resume` from the bottom up.
- A scene that enters paused (pushed below a pinned scene that pauses) gets `on_pause` right
  after `on_enter`, so every `on_resume` follows an `on_pause`. A paused scene that leaves
  gets `on_exit` only.
- A change reads the flags of the stack as it will be before it changes anything, so a
  scene whose flags changed (R55) fails it with the stack as it was. The leaving scene is
  taken out of the stack and exits; the scenes whose state changes are told; then the
  entering scene goes in and enters. Neither is on the stack while the others are told, so
  a `screenshot()` taken in `on_pause` shows only scenes that have entered. A pinned scene
  replaced by another tells the scenes below only what changes for them.

**A scene that throws ends the application** (R57). An exception from any call into a
scene — `on_enter`, `on_exit`, `on_pause`, `on_resume`, `on_resize`, `handle_event`,
`fixed_update`, `render` and its compositor, changed flags — and from a `global_action`
callback is logged and reaches SDL, which ends the application with `SDL_APP_FAILURE`, in
order: `finish()` gives every scene `on_exit`, then `teardown()`. Nothing is rolled back or
dropped. At shutdown a throwing `on_exit` is logged and the other scenes still exit.

**`passes_input`**, a scene flag:

```cpp
enum class scene_flags : std::uint8_t {
    none         = 0,
    hides_below  = 1,
    pauses_below = 2,
    passes_input = 4   ///< sees input and events, and passes them on to the scene below
};
```

Input and events go down from the top, the pinned scene first, and stop at the first scene
without `passes_input`; the scenes passed on the way see them too. The scenes below that
one get the neutral snapshot and no events, as covered scenes do today. Input never reaches
a scene paused by `pauses_below`. *Why "sees and passes on":* an FPS counter or a debug
overlay watches input without taking it.

| Scene | Flags |
|---|---|
| FPS counter | `passes_input` |
| console, pinned while open | `pauses_below` (freezes the game) or `none` (the game runs on) |
| pause menu, busy spinner | as today |

**A Quake-style console** is pinned while it is open, and toggled by a `global_action`
(`input_actions.md`), which fires even under a pausing scene and takes its press out of the
scenes' input:

```cpp
// What outlives the scene: the scene is pinned only while the console is open.
struct console {
    log_lines log;
    bool open = false;                                   // where the slide heads
    bool pinned = false;
    global_action toggle{"Console", {key::grave}, [this] {
        open = !open;                                    // closing: the scene slides up, then unpins
        if (open && !pinned) {
            pinned = true;
            pin_scene(std::make_unique<console_scene>(*this));
        }
    }};
};

class console_scene : public neutrino::base_scene {
    console& m_console;
    float m_slide = 0.0f;                                // 0: hidden, 1: fully down
    layer_id m_panel{declare_layer()};                   // what slides

    // Fixed while pinned (R55): freezes the game, takes the keyboard.
    scene_flags flags() const override { return scene_flags::pauses_below; }
    void handle_event(const event& e) override {
        m_line.edit(e);                                  // text, history; drops the toggle's backquote
    }
    void fixed_update(sim_duration dt, const input_snapshot&) override {
        m_slide = approach(m_slide, m_console.open ? 1.0f : 0.0f, dt.count() / 0.25f);
        if (m_slide == 0.0f && !m_console.open && m_console.pinned) {
            m_console.pinned = false;
            unpin_scene();                               // slid up: gone
        }
    }
    void render() override {
        style_of(m_panel).offset = {0, int((m_slide - 1.0f) * m_height)};
        auto panel = scoped_layer(m_panel);
        set_draw_blend_mode(blend_mode::blend);
        draw_rect_fill({0, 0, render_size().width, m_height}, color{0, 0, 0, 200});
        draw_log_lines();
        draw_prompt();
    }
};
```

The toggle pressed while the panel slides up turns it back down: the scene is still pinned.
The global action takes the key press from the scenes' snapshot, but the raw key and text
events still reach `handle_event()`, so the console drops the backquote that closes it. One
slot: while the console is open it is the pinned scene. KE runs a console like this one
without the typing (`games/ke/scenes/console_scene.hh`, RM10's exit demo).

The slide is the panel layer's `offset`; the translucency is the scene's blend over the
game — an overlay's, from its flags. Beyond the scene manager and the painter, the console
needs text input (sdlpp's `text_input_session`, not exposed by neutrino yet), `draw_text`
(FM3), a log backend (failsafe's `logger::set_backend`) and a command registry.

**The mouse cursor is not a scene.** It is SDL's hardware cursor, drawn by the OS: no layer
and no lag. sdlpp wraps `SDL_CreateColorCursor` and SDL 3.4's `SDL_CreateAnimatedCursor`.
The cursor is in window coordinates, so a pixel-art cursor must be scaled to the window:
`input/mouse_pointer.hh` does it (RM12, 2026-12-20).

### 2.12 Rendering into a texture

There are no explicit painters (R37). The one painter draws into a texture with
`texture::compose()` or `bind()`, as today, or `WITH_TARGET(tex[, clear]) { ... }`, which is
`bind()` for a block (R52):

```cpp
auto board = texture::create({256, 256}, texture_access::target);
board->compose([&] { draw_board(); });             // the free functions draw into board
draw_mesh(place, *board, {rotate_3d{.yaw = angle}}); // onto the scene's current layer (RM4)
```

| Use | How |
|---|---|
| baking a picture once | `compose()` once, and the same drawing as its restorer (below); a backdrop that fills a layer is an on-demand layer instead (KE's, since RM6) |
| brix's board rotation | a layer with `rotate_3d` in its style's effects (§2.19), or a texture made with `compose()` and drawn through a mesh: no readback either way |
| one effect over several layers (O3, closed by R61) | the same effect in each layer's style (§2.19), or a compositor that `compose()`s those layers' textures into one texture and draws it through the effect |
| a picture used many times, or in several scenes | a texture made once with `compose()` |

- **The texture belongs to its owner**, not to the texture allocator: made with
  `texture::create`, kept as long as the owner likes. After a reset the engine recreates it
  in place and calls its **restorer**, which the owner gives with `on_lost` (§3.9):

  ```cpp
  board->on_lost([this](texture& t) { t.compose([&] { draw_board(); }); });
  ```

  A target texture with no restorer is lost at a reset, and a lost texture ends the
  application (§3.9).
- **Inside `compose()` the painter state is the caller's.** A helper that changes the
  colour while drawing into the texture changes it for its caller too, unless it uses
  `scoped_state()` — the same rule as for layers. A restorer's caller is the engine: it
  draws with a state of its own, the defaults (§3.9).
- **A layered render-to-texture** — a texture with its own layers and compositor — is not
  supported. Nothing needs it yet; if something does, the painter can hold a stack of
  scene contexts and a scope can push one (R37).

A HUD needs no texture of its own (an on-demand layer does it). A transition has one, its
old picture, for as long as it runs (§2.19).

### 2.13 Quads

A picture of a registered atlas, named by its `atlas_address`, placed at a point or fitted
into a rectangle (render_model.md R50), held by its pivot (R51). Nothing here uses the
sprite layer's words.

```cpp
// flip_mode (flip_mode.hh): bit flags none, horizontal, vertical, diagonal (tiles)
// insets (geometry_types.hh): left, top, right, bottom
// anchor: a point of a picture -- anchor::fraction(x, y), anchor::pixel(x, y), or one of
// top_left, top_centre, top_right, centre_left, centre, centre_right, bottom_left,
// bottom_centre, bottom_right
struct quad_params {
    std::optional<anchor> pivot{};           // unset: the picture's own (image_bank_builder::add; top-left by default)
    float     scale{1.0f};
    flip_mode flip{};
    float     rotation_degrees{0.0f};
    color     tint{colors::white};           // colour and alpha, this call only
    insets    crop{};                        // pixels taken off the picture's own edges
};
enum class fit_mode : std::uint8_t { stretch, aspect, centre };

void draw_picture(point position, atlas_address picture, const quad_params& = {});
void draw_picture(const rect& dst, atlas_address picture, fit_mode = fit_mode::stretch, const quad_params& = {});
// + render_pos / render_rect forms
```

Placement rules — the old sprite path's in `world/draw_sheet_sprite.cc`, kept, and shared with it through `painter/draw_common.cc`:

- The picture is held by its **pivot**: a point of the whole picture, before crop, flip,
  scale and rotation, as a fraction of its size or in its own pixels, possibly outside it.
  Unset, it is the picture's own pivot, given with it to `image_bank_builder::add` or set on
  its `image_bank::entry` (top-left by default; §2.20).
- At a point, the pivot lands on `position`, snapped to whole pixels. In a rectangle,
  `fit_mode` places the picture and the pivot is where that puts it: `stretch` fills the rectangle;
  `aspect` takes the largest size inside with the proportions kept, centred; `centre` keeps
  the picture's own size, centred, and overflows a smaller rectangle.
- Scale and rotation work about the pivot in both forms; in a rectangle the scale
  multiplies the fitted size. Flip mirrors the picture and carries the pivot with it: at a
  point the picture swings round it (held by its top-left, a horizontally flipped picture
  lies to the left of the point); in a rectangle it stays in its box. A diagonal flip fits
  the picture with its axes swapped. Unscaled, the exact-integer `stretch` path is the
  seam-free one tilemaps use.
- A diagonal flip (tiles) goes through textured geometry (Tiled: diagonal first, then
  horizontal, then vertical).
- At 0° rotation the result is byte-identical to the unrotated path.
- `tint` modulates colour and alpha for this call only. On a premultiplied source it scales
  colour as well as alpha — one helper, shared with `draw_texture` and `draw_texture_quad`.
- `crop` takes pixels off the picture's own edges, before the flip, and leaves the rest
  where it would have been drawn; a crop that leaves nothing draws nothing. A picture
  sliding in is a crop plus the inset added to the point.
- An invalid address (an `atlas_id` never minted) draws nothing, and so does an empty
  picture (an atlas of only empty ones has no pages); an atlas that is not
  registered, an index out of range, a non-positive or non-finite scale, a non-finite
  rotation or pivot, a negative inset or an unknown `fit_mode` fail ENFORCE. A rectangle with no area
  draws nothing.
- A quad's source may also be a texture and a source rect — a layer, a scene canvas — not only an
  atlas picture (the Doom melt, §4.1): that is `draw_texture`, unchanged.
- The blend mode comes from the painter state, its form from the picture's alpha mode
  (§2.8).

### 2.14 Inspection

```cpp
// base_scene members
[[nodiscard]] std::span<const layer_id> layers() const;       // the base layer, then declaration order
[[nodiscard]] layer_info info(layer_id) const;                // size, redraw mode, pushed this frame, needs redraw
[[nodiscard]] const texture& layer_texture(layer_id) const;   // read-only: draw it, mesh it, dump it

// free functions
[[nodiscard]] painter_stats get_painter_stats();  // last frame: draw calls, target switches,
                                                  // layers combined, failed draws
[[nodiscard]] pool_stats texture_pool_stats();    // held and pooled, bytes; created, reused, destroyed
void trim_texture_pool();                         // destroys every pooled texture
```

A draw call can be stepped into and its effect inspected on the layer texture; layers and
scene canvases can be dumped with `texture::to_image()`.

### 2.15 Errors

- **ENFORCE at the caller's line:**
  - a draw or a painter state function with no scene current (R48);
  - an unknown atlas or picture index;
  - `push_layer` with a layer of a scene that is not being rendered, or `layer_id{}`;
  - `push_layer` outside a scene's `render()`;
  - `pop_layer` with nothing pushed;
  - `pop_layer` when the bound target is not the layer's: a `texture::bind()` scope
    outlived the layer;
  - a frame ending with a layer still pushed (the message names it);
  - drawing a layer's or a scene canvas's own texture into itself;
  - `style_of` in a scene that declared no layers, or on the base layer;
  - pushing a layer inside a compositor;
  - a call into a scene — its frame, an update, an event, any other — or a compositor,
    that ends with a `push_state()` not popped (the push is undone first);
  - `set_compositor` with an empty compositor, or inside the scene's own compositor;
  - a diagonal flip, a non-finite rotation or opacity, or a negative or non-finite scale
    in the style of a layer being drawn;
  - `pop_scene` or `replace_scene` with no scene below the pinned scene;
  - the argument checks of geometry, lines, fills and curves (§2.17).
- **Silent no-op:** an invalid address ("no picture"); drawing into a layer or scene canvas whose
  texture could not be made (§3.6), counted once, when the texture is refused.
- **Wrong arguments throw**, as today: a non-finite or non-positive scale, a non-finite
  rotation.
- **What only SDL can reject** — a failed call, a target that cannot be created — is logged,
  rate-limited per call site, and counted in `draw_failure_count()` and `painter_stats`.
- **Left current at a frame boundary** — the bound target still discarding after a
  `texture::bind()` scope ended out of order (§3.1) — is reset, logged (rate-limited) and
  counted, and the frame draws.

### 2.16 Below the painter

Still public, built on the same painter:

- **`draw_geometry`, wide lines and curves** — triangles with per-vertex colour, untextured or
  showing a picture or a texture; every other draw can be expressed with them (§2.17, RM3).
- **Meshes and effects** — `draw_mesh` on atlas pictures, layer textures and scene canvases (§4.2,
  RM4).
- **Text** — `draw_text(point, std::string_view, const font&, const text_params& = {})` and
  the wrapped `rect` form, drawn immediately on the current layer; planned in
  [`font_plan.md`](font_plan.md) (RM7).

### 2.17 Geometry, lines and curves

RM3, designed 2026-12-08 (render_model.md R58). Three headers in `video/painter/`. What
draws goes through the painter like every other draw: the painter state's blend, clip and
target; ENFORCE with no scene current; what only SDL can reject logged and counted (§2.15).

**Triangles** (`draw_geometry.hh`):

```cpp
struct uv_pos { float u{}; float v{}; };       // 0..1 across the picture or the texture
struct vertex {
    render_pos position;                        // render space; a whole number is a pixel's corner
    color      color{colors::white};            // multiplies the texture; untextured, the colour
    uv_pos     uv{};                            // unused untextured
};
enum class uv_wrap : std::uint8_t { clamp, repeat };

// the vertices in threes
void draw_geometry(std::span<const vertex> vertices);
void draw_geometry(std::span<const vertex> vertices, atlas_address picture);
void draw_geometry(std::span<const vertex> vertices, const texture& source,
                   uv_wrap wrap = uv_wrap::clamp);
// every three indices a triangle
void draw_geometry(std::span<const vertex> vertices, std::span<const int> indices);
void draw_geometry(std::span<const vertex> vertices, std::span<const int> indices,
                   atlas_address picture);
void draw_geometry(std::span<const vertex> vertices, std::span<const int> indices,
                   const texture& source, uv_wrap wrap = uv_wrap::clamp);
```

- Coordinates are continuous, as for `draw_rect_fill`: a pixel is drawn when its centre is
  inside a triangle, so the vertices (x, y), (x + w, y), (x + w, y + h), (x, y + h) cover the
  pixels of `draw_rect_fill(rect{x, y, w, h})`. Under `pixel_snap::logical` every position is
  rounded to a whole logical pixel, as `draw_texture_quad`'s corners are.
- Without indices the vertices are taken in threes; with them every three indices make a
  triangle, so indices given and none of them draw nothing, whatever the vertices (a mesh
  whose triangles were all culled). No vertices draw nothing.
- Untextured, the vertex colours are the colours, interpolated across each triangle; the
  draw colour is not read.
- **An atlas picture:** uv 0..1 spans the picture, wherever its atlas put it; its page and
  placement are resolved at the call. A uv outside 0..1 fails ENFORCE: it would show the
  picture's neighbours on the page. An invalid address or an empty picture draws nothing;
  an unknown atlas or index fails ENFORCE, as in §2.13.
- **A texture** — a layer's, a scene canvas, one of the game's own: uv 0..1 spans the whole
  texture. `clamp` holds the edge texels beyond it, `repeat` tiles it. A renderer that cannot
  wrap a texture whose width or height is not a power of two (SDL's `texture_wrapping`
  property false) clamps it along each such side; a draw whose uv leave 0..1 along such a
  side is logged, rate-limited per call site, and counted in `draw_failure_count()`. The
  renderer's address mode is set for the draw and put back after it. Drawing a layer's or a
  scene canvas's texture into itself fails ENFORCE (§2.15).
- The vertex colour multiplies the texel. On a premultiplied source (layers and scene canvases,
  §2.8) it is premultiplied first, by the helper `tint` uses.
- ENFORCE: without indices, a vertex count that is not a multiple of three; an index count
  that is not; an index out of range; a non-finite position or uv.
- **The software renderer** — SDL 3.4's, the fallback without a GPU and the renderer the
  tests run on — draws two triangles that make an axis-aligned rectangle in one colour as
  a copy or a fill, and that shortcut has three defects, accepted (R58):
  - a textured rectangle leaves its colour on the texture: the texture's next draw without
    a tint comes out tinted;
  - its uv are read from two corners, `v` unchecked: a clamp beyond the edge stretches the
    texture over the rectangle, and a mapping turned against the corners comes out
    unturned;
  - an untextured rectangle is blended with `blend`, whatever the painter's blend.

  `draw_texture_quad` goes the same way. GPU renderers draw them as triangles; the tests
  use triangles where the shortcut would change the result. It also cuts every vertex
  position to whole pixels, toward zero (`SW_QueueGeometry`), so a fractional corner lands
  up to a pixel up and left; GPU renderers keep the fraction.

**Lines** (`draw_lines.hh`):

```cpp
enum class line_end    : std::uint8_t { flat, extended, round };
enum class line_corner : std::uint8_t { sharp, cut, round };
struct line_params {
    float              width{1.0f};
    std::vector<color> width_gradient;          // edge to edge, spread evenly
    std::vector<color> length_gradient;         // first point to last, spread evenly
    line_end           ends{line_end::flat};
    line_corner        corners{line_corner::sharp};
    float              cut_angle{29.0f};        // degrees; sharp corners narrower are cut
};
enum class closed : bool { no, yes };

void draw_line(point a, point b, const line_params& p);                                  // + render_pos form
void draw_polyline(std::span<const point> points, const line_params& p, closed = closed::no); // + render_pos form
void draw_rect(const rect& r, const line_params& p);
void fill_polygon(std::span<const render_pos> points);                                   // the draw colour; + point form
void fill_polygon(std::span<const render_pos> points, const color& c);                   // + point form
```

`line_params` says how a line is drawn and is passed with each call, as `quad_params` is to
`draw_picture`; the pattern (solid, dashed, dotted) is the scene's `line_style` (§2.4).

- **Points name pixels**, int and float alike, as in `draw_line` and SDL: the point (x, y)
  is the pixel whose top-left corner it is, and the centre line runs through pixel centres,
  (x + 0.5, y + 0.5). A line of width 1 along a row or a column covers the pixels the
  one-pixel `draw_line` covers (a diagonal one covers what its polygon covers, which a
  stepped one-pixel line does not), and odd widths are crisp: a line of width 5 along row y
  covers rows y − 2 … y + 2. Fills are
  continuous, like `draw_geometry`, so a 1-px outline drawn on the points of a fill lies on
  its left and top edge pixels and just outside its right and bottom ones. Under
  `pixel_snap::logical` the points are rounded before the line is built, so its width stays
  exact.
- **Colour.** Both gradients are colours spread evenly and interpolated between; one colour
  is a solid line.
  - `width_gradient` runs from the left edge to the right edge, as seen walking from the
    first point to the last on screen.
  - `length_gradient` runs over the whole length; a closed polyline's comes back round to
    its first point.
  - Spacing is even; a colour given more than once holds over more of the line:
    `{red, red, red, clear}` fades only in the last third.
  - Given both, they multiply per channel: an alpha profile across the width, a colour ramp
    along the length. Given neither, the draw colour.
- **Ends** of an open polyline and of every dash: `flat` at the end pixels' outer edges, so
  the end points' pixels are covered as `draw_line` covers them; `extended` goes on half the
  width past the end points, square, and at least half a pixel, so at width 1 it is `flat`;
  `round` adds a half disc of half the width round each end point, its left half in the
  `width_gradient`'s left colours and its right half in the right ones. **Corners** of a
  polyline: `sharp`, the edges meet in a point; `cut`, the point is cut off flat; `round`. A
  sharp corner narrower than `cut_angle` degrees is drawn cut, so narrow angles make no long
  spikes; the default, 29°, is SVG's miter limit of 4. A U-turn is cut at the turn pixel's
  outer edge, as a flat end is, or round with round corners. Round ends and corners are
  flattened to the curves' default tolerance, 0.25 px, never more than a quarter turn a
  step.
- **Corners do not overlap.** Where the line turns, the segments' outer sides end square at
  the point and a wedge fills between them, to the point, cut or round; their inner sides
  meet on the bisector. A translucent line is so blended once everywhere, except where it
  crosses itself, and where it turns on a segment shorter than the corner needs (half the
  width at a right angle; a segment between two corners lends each half its length) —
  which includes a dash that ends or starts just past a corner. There the inner sides
  overlap; nothing is drawn beyond the line.
- **Pattern:** the scene's `line_style` (§2.4) applies, as it does to the one-pixel
  `draw_line`. Dashed, the centre line is cut into dashes of `dash` and gaps of `gap` pixels,
  counted along the whole polyline and across its corners from the first pixel's outer
  edge, so the first dash covers `dash` pixels; each dash has the line's ends, and a corner
  inside a dash keeps the line's corners. A closed polyline is dashed once round. Dotted, a
  dot as wide as the line every `spacing` pixels from the first point, centred on a pixel:
  a square, or a disc with round ends. The style's `offset` starts the pattern that far in:
  an open line's first dash is cut short, or it starts in a gap; a closed line's dash it
  starts in wraps back over its end, still once round. The lengths a pattern uses are finite and at least
  one pixel: `set_line_style`, `push_state` and `scoped_state` fail ENFORCE otherwise (§2.4),
  so every pattern ends.
- `draw_line(a, b, p)` is `draw_polyline` over {a, b}. `draw_rect(r, p)` draws along the
  border pixels of `r` — those `draw_rect(r)` draws — closed and clockwise, so
  `width_gradient` runs from the outside in; a wider line grows to both sides. A rectangle
  one pixel wide or high is the line along it, with flat ends; one of a single pixel, or
  with no area, draws nothing. A polyline of fewer than two distinct points draws nothing;
  points in a row closer than a thousandth of a pixel count once, as does a closed
  polyline's last point that close to its first.
- Each call is one draw: all its triangles, dashes included, reach SDL in one geometry call.
- `fill_polygon` fills a simple polygon of either winding, by ear clipping; a convex one is a
  fan. A polygon that is not simple fails ENFORCE: an edge crossing another, or touching it —
  a corner on another edge, two corners meeting; split such a shape into two calls. Its edges
  are checked on every call, O(n²) like the clipping (a 200-point ellipse is about 20 000
  segment tests); convex polygons skip both. Points in a row closer than a thousandth of a
  pixel count once, as does a last point that close to the first. Fewer than three points, or
  all of them on one line, draw nothing. Gradients and textures are `draw_geometry`'s. The
  maths — convexity, simplicity, ear clipping — is euler's (`euler/geometry/polygon.hh`); its
  triangles have no T-junctions, which rounded corners could open into cracks.
- Under `pixel_snap::logical` the polygon is checked and cut as given, and only the corners
  of its triangles are rounded, as `draw_geometry` rounds its vertices. Rounding first would
  fail valid shapes: the top and bottom of a thin ellipse fall on the same pixel row and the
  polygon touches itself. Where rounding folds a sliver over, a few pixels can blend twice.
- ENFORCE: a non-positive or non-finite width, a `cut_angle` outside 0..180 or non-finite, a
  non-finite point, an unknown end or corner.
- `draw_line_thick` keeps its calls and draws through `line_params` with round ends on the
  GPU; it swept a round brush on the CPU, a pixel at a time, before. Its pixels differ
  slightly; a width that is not positive and finite fails ENFORCE, where it was a counted
  draw failure, and equal points draw nothing, as for every wide line. One-pixel lines,
  anti-aliased lines and circles keep sdlpp's pixel-exact drawing.
- The strokes of `draw_arrow` and `draw_cross` thicker than a pixel are drawn the same way
  (since 2026-12-20): the shaft, each side of the head and each diagonal a wide line with
  round ends, as wide as the thickness. They went through sdlpp's round brush, whose widths
  came out odd (2·round(t/2)+1: 3 pixels for a thickness of 2). One pixel thick, they keep
  sdlpp's lines. The world forms' wide strokes run through the end world pixels' centres,
  as `draw_line_thick`'s.
- On the software renderer (below) a line's fractional vertices are cut to whole pixels:
  gradient bands, round ends and corners and diagonal edges land up to a pixel up and left.
  The renderer's rectangle shortcut never applies to a line or a fill: no two of their
  triangles in a row share two corners, so the painter's blend is kept. (The renderer tells
  shared corners by index; given no indices it takes equal vertices for shared ones, so lines
  and fills are always drawn indexed.)

**Curves** (`draw_curves.hh`) are functions returning points. They draw nothing and need no
scene; the points are drawn with `draw_polyline` or filled with `fill_polygon`.

```cpp
std::vector<render_pos> quadratic_bezier(render_pos p0, render_pos c, render_pos p1, float tolerance = 0.25f);
std::vector<render_pos> cubic_bezier(render_pos p0, render_pos c0, render_pos c1, render_pos p1,
                                     float tolerance = 0.25f);
std::vector<render_pos> catmull_rom(std::span<const render_pos> through, closed = closed::no,
                                    float tolerance = 0.25f);
std::vector<render_pos> arc(render_pos centre, float radius, float from_degrees, float to_degrees,
                            float tolerance = 0.25f);
std::vector<render_pos> ellipse(render_pos centre, float rx, float ry, float tolerance = 0.25f);
```

- `tolerance` is the furthest, in pixels, the straight segments between the points stray
  from the true curve.
- The end points are included. An ellipse is closed and its first point is not repeated:
  `draw_polyline(…, closed::yes)` or `fill_polygon`.
- An ellipse is always a simple polygon, the ends of both axes among its points: a point that
  float rounding would put on an axis, or on the point before it, is left out (it is within a
  float step of the axis). One too thin to keep three points that way — a radius of zero, or
  one rounding away at its coordinates, as in a squash animation reaching zero — comes back as
  its long axis, two points: it fills nothing and outlines a line, and never fails
  `fill_polygon`.
- `catmull_rom` passes through every point; it is centripetal, so close points make no cusps
  or loops. Open, the missing neighbour at each end is the end's neighbour mirrored through
  it, so the end pieces leave straight towards the next point. Closed, it joins the last
  point to the first. Points repeated in a row count once.
- Angles are degrees clockwise from +x on screen, as rotations are; `arc` runs from
  `from_degrees` to `to_degrees`, clockwise when `to_degrees` is the larger.
- A curve segment is cut into at most 65 536 pieces: one so large that it would need more —
  a radius around 10⁸ px at the default tolerance — comes out coarser, so its points stay
  bounded.
- The flattening is euler's (`euler/geometry/flatten.hh`): the points lie on the curve, and
  how many follows from a bound on its second derivative, so the tolerance holds everywhere.
- ENFORCE: a non-finite point or angle, a non-positive or non-finite tolerance, a negative or
  non-finite radius.

### 2.18 Meshes

RM4, designed 2026-12-15 (render_model.md R60). A picture or a texture drawn through a grid
whose corners effects move, recolour or point elsewhere: a waving flag, a card turning in
3-D, a lens, heat haze. Two headers in `video/painter/`; drawing goes through `draw_geometry`
(§2.17), so the painter state, snapping and the checks there apply.

**Drawing** (`draw_mesh.hh`):

```cpp
struct grid_size { int cols{9}; int rows{9}; };   // the default is RM4's seam test's

struct mesh_params {
    grid_size grid{};                  // unused with no effects (one quad), but checked
    color tint{colors::white};         // every corner's starting colour
    std::optional<rect> source;        // the part shown, in the source's own pixels
    uv_wrap wrap{uv_wrap::clamp};      // a texture's; a picture always clamps
};

class mesh_grid {                       // what an effect is given
public:
    int cols() const;
    int rows() const;
    vertex& at(int col, int row);              // (cols + 1) × (rows + 1) corners
    std::span<vertex> corners();               // the same, row by row
    uv_pos place(int col, int row) const;      // where it sits in the grid, 0..1; never changes
    render_rect bounds() const;                // the corners' box now, after the effects so far
};

using mesh_effect = std::function<void(mesh_grid&)>;
mesh_effect per_corner(std::function<void(uv_pos place, vertex& corner)> rule);

void draw_mesh(const rect& dst, atlas_address picture,
               std::span<const mesh_effect> effects, const mesh_params& params = {});
void draw_mesh(const rect& dst, const texture& source,
               std::span<const mesh_effect> effects, const mesh_params& params = {});
// and the same with a braced list of effects, and with a render_rect
```

One call:

1. lays (cols + 1) × (rows + 1) corners evenly over `dst`; each shows the matching point of
   the source, or of its `source` part, and has `tint` as its colour;
2. calls each effect in order with the whole grid;
3. for a picture, cuts each triangle that shows beyond its edges along them and clamps the
   points, so its neighbours on the atlas page never show;
4. draws the cells, two triangles each, with `draw_geometry`.

- **An effect** is any callable taking `mesh_grid&`: an object with `operator()`, a plain
  function, a lambda. It may read and change every corner: its position, its colour, the
  point it shows. Neighbouring cells share corners, so the picture stays in one piece.
  Effects multiply colours rather than set them, so the tint and earlier effects stay.
- **The scene owns its effects.** It keeps them as members, changes their fields in
  `fixed_update` (or calls `advance(dt)`) and draws them in `render()`; a paused scene's
  effects stand still. `{m_wave}` copies an effect into the draw's list; `std::ref(m_wave)`
  does not.
- **The grid** is the caller's: the default, 9×9, suits a picture of ordinary size; a large layer or a
  wave with several crests needs more along its direction (`{.grid = {2, 32}}`). Between two
  corners an edge is straight; under perspective a cell's two triangles stretch the source
  differently, which shows as a bend along its diagonal unless the cells are small.
- **A picture is clamped per pixel**, as a texture's `clamp` is: an effect reaching past its
  edge stretches the edge pixels. Clamping the corners alone would squeeze the picture into
  the cells that cross an edge, so a triangle crossing one is cut along it first (a
  triangle is affine in what it shows, so the cut is exact; an edge two triangles share is
  cut at one point, so no crack opens). A texture follows `wrap`: `repeat` tiles, so
  contents can scroll inside it.
- **The corners are checked after the effects**: one not finite fails before it is
  clamped or drawn. `mesh_grid::at` and `place` fail outside the grid.
- **With effects, each triangle is drawn with corners of its own.** The software renderer
  (§2.17) draws two triangles in a row that share two corners and make an axis-aligned
  rectangle as a copy, which cuts its position and size to whole pixels apart — cells at
  fractional places would leave a pixel between them — and leaves the corners' colour on
  the texture. GPU renderers expand indices into vertices anyway.
- **With no effects the mesh is one copy** of the source or its part, as `draw_texture`
  draws one (and `draw_picture` a stretched picture): pixel for pixel the same, the tint
  put back after. As a quad of triangles the software renderer would rebuild the copy's
  source from the points and truncate it, a texel off on a page whose width is not a
  power of two, and leave the tint on the texture. On the software renderer, at a
  fractional `dst` without snapping, the copy and the triangles of a mesh with effects can
  end a pixel apart at the right and bottom: the copy cuts its position and size to whole
  pixels apart, the triangles each corner.
- An invalid picture address, an empty picture and a `dst` with no area draw nothing and
  call no effect; a `source` part given for an empty picture is not inside it.
  ENFORCE: no scene current; a rectangle that is not finite, or whose far edges are not; a
  grid below 1 or above 256 either way; an empty effect; an unknown `wrap` (a texture's);
  an unregistered atlas or an index out of range; a `source` part outside the source or
  with no area; the texture being drawn into (before any effect runs); a corner not finite
  after the effects.

**The built-in effects** (`mesh_effects.hh`), Simplex's in neutrino's units. Distances are
render pixels, angles degrees, anchors measured on the shape's current box (a fraction of its
width and height, or `anchor::pixel` render pixels from its top-left corner):

| Effect | Fields | What it does |
|---|---|---|
| `wave_horizontal` | `amplitude`, `frequency` (waves down the grid), `phase` (in waves), `speed` (waves a second) | moves each row sideways along a sine; `advance(dt)` moves the phase |
| `wave_vertical` | the same, across the grid | moves each column up and down |
| `skew_horizontal` | `angle` (−90..90) | slants the shape about its middle: the vertical edges turn clockwise |
| `skew_vertical` | `angle` (−90..90) | slants it about its middle: the horizontal edges turn clockwise |
| `perspective` | `top`, `bottom` (fractions of each row's width) | narrows the rows from top to bottom: a trapezoid |
| `pinch_punch` | `centre` (anchor), `radius` (fraction of the box), `amount` | above 0 bulges out, below 0 pinches in |
| `rotate_3d` | `pitch`, `yaw`, `roll` and their `*_speed`, `pivot` (centre), `perspective` (2), `shade` (0) | turns the grid in 3-D and projects it; `advance(dt)`; `shade` darkens the far corners |

A shape turned past 90° shows its mirrored back; a card flip changes pictures at 90°.

- **A default-made effect changes nothing**: no amplitude, no angle, widths kept, no
  amount, no turn. Each checks its fields when it runs and fails (ENFORCE, naming itself)
  on one it cannot draw with: a field that is not finite; a skew of 90° or more either
  way; a negative `radius` or `perspective`; a `shade` outside 0..1. `advance()` fails on a
  speed or a step that is not finite, and changes nothing then. What the effects work out
  from finite fields stays finite, however far from 1 they are: the waves' angles and
  `rotate_3d`'s projection are worked out in double.
- **The waves** move a row (a column) by `amplitude × sin(2π(frequency × v + phase))`,
  `v` where the row sits in the grid (`place`), so the wave is laid on the grid, not on
  the shape the effects before left.
- **The skews** turn the edges about the middle of the shape's box, clockwise for a
  positive angle, as rotations are: `skew_horizontal` moves each corner sideways by its
  height above the middle × tan(angle) (the top right, the bottom left); `skew_vertical`
  moves it down by its distance right of the middle × tan(angle).
- **`perspective`** moves each row's corners across, about the row's own middle (halfway
  between its end corners), scaling their distances from it by `top` at the top row,
  `bottom` at the bottom and in between along the grid: a row a wave moved keeps its
  place. Only across: a row an effect before tilted gets steeper, not shorter.
- **`pinch_punch`** measures a corner's distance from `centre` in the box's width and
  height; within `radius` it moves the corner away from the centre by a factor of
  `1 + amount × (1 − distance / radius)²`. A `radius` of 0, or a box with no width or
  height, changes nothing.
- **`rotate_3d`** turns about `pivot` by `roll` in the plane, then `yaw` about the
  vertical axis (above 0 the right side goes away), then `pitch` about the horizontal
  axis (above 0 the top goes away), and projects from `perspective` × the box's larger
  side away: a corner `z` further away is drawn `eye / (eye + z)` as large (at most 100
  times, for one that comes near the eye). A `perspective` of 0 draws it flat. `shade`
  multiplies the colour (not the alpha) of a corner that went away by
  `1 − shade × min(z / (larger side / 2), 1)`, so with `shade` 1 one half the larger side
  away or further is black; corners that came nearer keep theirs.
- **`advance(dt)`** adds `speed × dt` to a wave's phase, kept within 0..1, and each
  `*_speed × dt` to its angle, kept within 0..360, so a value advanced for hours keeps
  its precision. It takes any `std::chrono` duration (`sim_duration` is one).
- **The default grid, 9 × 9,** is the seam test's (RM4 step 2, decided with the user
  2026-12-15): the fewest cells with which a turned picture shows no bend. Under a turn
  each triangle shows the picture affinely, where the true projection is not, and the
  difference shows as a bend along a cell's diagonal. The test turns a 128-pixel picture
  every way (pitch and yaw 0..85°, roll 0..90°) at the default perspective and measures,
  in render pixels, how far a point drawn strays from where the true projection puts the
  point of the picture it shows: 0.45 with 9 × 9 cells, under half a pixel, and 0.57
  with 8 × 8 (7 × 7: 0.72, 6 × 6: 0.96; 10 × 10: 0.37). A larger picture needs more
  cells: the stray grows with the size and falls with the square of the cells.

```cpp
wave_horizontal m_wave{.amplitude = 3, .frequency = 1.5f, .speed = 1};
rotate_3d m_turn{.yaw_speed = 90, .shade = 0.5f};

void fixed_update(sim_duration dt, const input_snapshot&) override {
    m_wave.advance(dt);
    m_turn.advance(dt);
}
void render() override {
    draw_mesh(flag_rect, m_flag, {m_wave}, {.grid = {2, 24}});
    draw_mesh(card_rect, m_card, {m_turn});
    draw_mesh(lens_rect, m_map, {per_corner([](uv_pos place, vertex& c) { /* pull c.uv to the middle */ })});
}
```

### 2.19 Layer effects and transitions

RM5, designed 2026-12-15 (render_model.md R61). A layer combined through a mesh, and one
scene changing into another through a transition drawn over the new one.

**Layer effects** (`layer_style.hh`, §2.7):

```cpp
struct layer_style {
    // … the flat fields of §2.7 …
    std::vector<mesh_effect> effects;      // R60's effects, in order; none: one quad, as before
    std::optional<grid_size> grid;         // unset: sized from the layer
};

style_of(m_board).effects = {std::ref(m_turn)};   // once; m_turn changes in fixed_update
style_of(m_world).effects = {m_wobble};           // or a copy, set again when it changes
```

- **The flat style first, then the effects.** The grid is laid where the flat style puts
  the layer: its `source` part, on its `destination` or in place, flipped, scaled and
  turned about the pivot, moved by the offset. The effects then run on it in order, as in
  `draw_mesh` (§2.18): in render units, anchors on the shape's current box, the waves laid
  on the grid.
- **A layer that mirrors the scene canvas, drawn whole, is laid over the render area,** as a
  layer with its own `size` is, though it holds only the pixels the window shows. Where
  an overscan or an integer scale on a smaller window cuts the render area off, the cells
  laid there are cut off by where they were laid, before the effects, and not drawn; a
  point an effect moves past the texture's edge is still clamped. So the same effect on
  the same grid moves both kinds of layer alike under any presentation (decided with the
  user in step 4: laid over the part held, as step 1 had it, the wave's rows fell
  elsewhere in each).
- **Drawn as `draw_mesh` draws a texture:** every corner's colour starts as the `tint`,
  its alpha as the `opacity`, the blend is the style's (§2.8), and the layer's texture is
  clamped. With no effects the layer is one quad, as before, pixel for pixel.
- **The grid, unset, is sized from the layer:** ⌈9 × √(L / 128)⌉ cells each way, at
  least 9 and at most 256, L the larger side of the rectangle the flat style gives, in render units. A
  layer turned any way then strays under half a render unit, the measure of
  `draw_mesh`'s default (§2.18): 21 × 21 for a layer 640 units wide. Set, it is used as
  given.
- **The effects are values the scene owns.** It changes them through `style_of(id)` in
  `fixed_update`: by setting the list again, or once through `std::ref` to an effect it
  keeps as a member and advances. A paused scene's layers stand still.
- **`draw_layer(id, settings)`** takes effects and a grid too: a compositor can draw a
  layer twice, once bent.
- **One effect over several layers** (O3, closed by R61): the same effect in each layer's
  style warps them alike, one mesh per layer, on the same rectangle with the same grid,
  under any presentation. One warp over the layers together is a
  compositor that `compose()`s them into one texture and draws it through the effect
  (§2.12).
- **Part of a layer** stays compositor code: `draw_mesh` over part of `c.texture(id)`
  (§2.9, §4.1).
- **The mouse** reaches a UI on the layer through the flat style only: a bent layer is
  clicked where the unbent one would be (decided with the user, R61).
- **Checks,** when the layer is combined: those of `draw_mesh` (a grid outside 1 to 256,
  an empty effect, a corner not finite after the effects), and, with effects or without,
  a `source` with no area or not inside the layer (decided with the user, R61). For a
  layer that mirrors the scene canvas, inside means inside the render area and on the part of
  it the target holds: an overscan or an integer scale can cut some off.

**Transitions** (`scene/transition.hh`; the built-ins in `scene/builtin_transitions.hh`; the calls
in `scene_stack.hh`):

```cpp
replace_scene(std::make_unique<play_scene>(), melt{.seed = 7});
push_scene(std::make_unique<map_scene>(), slide{.direction = transition_direction::left});
pop_scene(crossfade{.duration = sim_duration{0.3f}});

class transition_frame {                       // what draw() is given
public:
    const texture& old_picture() const;        // the window's last frame, its render area
    render_rect area() const;                  // the render area, where it lands
    rect pixels(const render_rect& part) const;           // that part, in old_picture's pixels
    void draw_old(const render_rect& part, const render_rect& dst,
                  color tint = colors::white) const;      // a part of it, moved or faded
};

struct iris {                                  // a game's own: any movable type with these
    void update(sim_duration dt);              // once per fixed step
    void draw(const transition_frame& f) const;   // over the new scene, every frame
    bool finished() const;                     // read after each update
};
```

- **Given to the stack calls:** `push_scene(next, t)`, `replace_scene(next, t)`,
  `pop_scene(t)`. A transition is a value, as an effect is: held type-erased and
  move-only in `transition`. `pin_scene` and `unpin_scene` take none; the pinned scene
  takes no part and is drawn above any transition.
- **The old picture is the window's last frame,** the pinned scene excepted. At the
  change, before it is made, the visible scenes are drawn again into a pooled texture of
  the window's size, on the same pixels, and the window pixels whose centres are in the
  render area are kept, 1:1, on the window's pixel grid: a render area that starts inside
  a pixel (an overscan, an integer scale larger than the window) lands where it was on
  every renderer. The texture
  comes from the pool and goes back when the transition ends (§3.3). It is the stack as it
  is at the change: of several changes in one event pump, a later one shows the stack the
  earlier ones left (decided with the user in the step-2 review). Where the render area
  reaches past the window (an overscan, an integer scale on a smaller window), the picture
  covers it all but holds nothing there: `draw_old` draws only the pixels the window
  showed, and what is below shows where a slide or a melt moves the rest (decided with the
  user in step 4: black there, the slide showed a black band and the melt black chunks).
- **Known limit: a translucent clear is darker in the old picture.** The texture the
  scenes are drawn again into is premultiplied, as every target is (§2.8), while the
  window holds colour as it is drawn. A bottom scene that clears to a translucent colour
  is stored there times its alpha, so wherever that clear shows, the transition's first
  frame is darker than the window was. `screenshot()` shows it as the window does: its
  texture is straight. Left as it is by the user (2026-12-27).
- **The change is made at once.** A replaced or popped scene gets `on_exit` as without a
  transition; only its picture stays. The new scene (pushed, replacing, or uncovered by the
  pop) is entered and drawn every frame, but held until the transition ends: no
  `fixed_update` and no input (events, the snapshot, its UIs'). It gets `on_pause` right
  after `on_enter` (uncovered by a pop, it stays paused), and `on_resume` at the end (R29).
  Global actions and the pinned scene run as always.
- **Its time is the fixed steps.** `update(dt)` runs once per fixed step, before the
  scenes', and not while a pausing pinned scene stops the stack. `finished()` is read after
  each update; true ends the transition: the old picture goes back to the pool, the new
  scene is resumed and takes input from the next step.
- **It draws over the new scene.** Every frame, after the new scene's `render()` and
  compositor, `draw()` draws onto the scene canvas of the new scene (or into the window, where that
  scene draws straight there, R44), before any scene above it and the pinned scene. It
  starts with the default painter state. The engine calls it itself; `get_compositor()` and
  `set_compositor()` stay the game's.
- **A change while one runs** ends it first. The new change's old picture is taken with the
  running transition drawn, as the screen shows it; the running transition then ends (its
  scene resumed), and the change is made, with its own transition or none. Nothing queues
  and nothing is refused. A change that leaves no scene drops its transition.
- **A transition that throws ends the application** (R57).
- **`pixels(part)` is the pixels whose centres are in the part,** so parts that meet give
  pixel rectangles that meet. An edge less than half a pixel outside the render area is
  taken on its edge: it takes no pixel outside, also where the area's edge lies on a
  pixel's centre and the next pixel starts at once, so a part computed in floats is not
  refused for a rounding error (fixed in the step-3 review: `0.3 + 50.7` ends an ulp past
  51 and was refused on a render area at x 24.5). A part with no area draws nothing, as a
  wipe's does at its end; a part whose `pixels(part)` is not inside the old picture fails
  ENFORCE, as a layer's `source` does (decided with the user in step 2), a part far outside
  too: it is judged in double, not wrapped.
- **`draw_old` draws in whole pixels** of the target, which lies on the window's grid as
  the old picture does. A part drawn where it was lands on `pixels(part)`, the pixels it
  came from. One drawn at its own size moves those pixels by whole pixels as they are, so
  parts moved together still meet; a part with no pixel there draws nothing (decided with
  the user in the step-2 review). One drawn at another size covers the pixels whose
  centres are in `dst`, with the old pixels from the one under the first one's centre to
  the one under the last one's: parts that meet cover pixels that meet, and a part
  narrower than a pixel of the old picture draws too, as a melt's columns are after the
  render size grows (decided with the user in the step-3 review; drawn as `pixels(part)`
  stretched, such a column had no pixel and left a seam). With the painter state's blend
  and clip (decided with the user in the step-2 review).
- **Nothing `draw_old` draws leaves the render area,** as with every draw: the logical
  presentation keeps a draw to its pixels, and `draw_old` and `fade_through`'s fill, drawn
  with it off, keep to the same pixels themselves, and to the painter state's clip on them
  (fixed in the step-3 review: a slide drew into a letterbox's bars).
- **An old picture that cannot be made** (no texture: memory, a size refused) drops the
  transition: the change is made as without one, and logged; the texture's failure is
  counted (§3.6). **A transition that holds none** (moved from) fails ENFORCE at the
  stack call; nothing is queued (both decided with the user in step 2).
- **A reset that loses the old picture** (a targets reset clears it; a device reset makes
  it again cleared, or cannot make it) ends the transition at the next fixed step, its
  scene resumed then; until then `draw()` is not called (decided with the user in the
  step-2 review). The picture cannot be taken again: the scenes it showed may be gone.

| Transition | Fields | What it does |
|---|---|---|
| `melt` | `columns` (160), `speed` (1: Doom's), `seed` (0) | Doom's: the old picture in columns that start falling after random delays, each within one step of its neighbour's, with Doom's acceleration; the same seed falls the same way |
| `crossfade` | `duration` (0.5 s) | the old picture fades out over the new scene |
| `fade_through` | `duration` (1 s), `color` (black) | the old picture fades to the colour in the first half; the colour fades to the new scene in the second |
| `wipe` | `duration` (0.5 s), `direction` (left) | an edge moving in the direction uncovers the new scene; the old picture stays still |
| `slide` | `duration` (0.5 s), `direction` (left) | the whole old picture slides out in the direction, moved by whole pixels, uncovering the new scene |

```cpp
struct melt {                          // each built-in: fields, and a transition when given
    int columns = 160;
    float speed = 1.0f;
    std::uint64_t seed = 0;
    operator transition() const;       // checks the fields, then holds the running state
};

transition inner = crossfade{};        // a game's own transition can draw through one
```

- **A built-in is a struct of fields,** written with designated initialisers, with an
  implicit conversion to `transition`. Given to a stack call, its fields are checked once
  and it becomes a transition that holds its running state, out of sight. A game's own
  transition can hold one and call its `update`, `draw` and `finished` (decided with the
  user in step 3).
- `direction` is `transition_direction::left`, `right`, `up` or `down`: where the edge or
  the old picture moves. Left when not given (decided with the user in step 3).
- **Linear in time.** The progress is the time since the change over the duration, at most
  1, summed from the fixed steps. A game wanting another curve writes its own transition.
- **A timed built-in ends at the step nearest its duration:** the first update after which
  less than half a step remains (decided with the user in the step-3 review). 1/100 s and
  1/50 s are a little short as floats, and 50 steps of 1/100 s sum to just under 0.5 s:
  ending at the first update that reaches the duration, a 0.5 s crossfade took 51 of them.
- **Each built-in checks its fields** when it is given: a duration that is not finite or is
  below 0; a speed that is not finite or not above 0 (a melt of speed 0 would never end);
  `columns` outside 1 to 4096; a `fade_through` colour that is not opaque (a translucent
  one would cut from the old picture to the new scene at the middle); a direction that is
  none of the four. A duration of 0 ends at the first update, and a frame drawn before it
  shows the end, the new scene alone: a transition of 0 s looks like none (speed 0, the
  colour and the duration of 0 decided with the user in step 3).
- **The melt in numbers, Doom's:** each column waits 0 to 15 ticks, the first a random
  number, each next one its neighbour's delay, the same, one more or one fewer, kept within
  0 to 15. Then it falls 1, 2, 4, 8 and 16 rows in its first ticks and 8 rows a tick after.
  A row is 1/200 of the render area's height and a tick 1/35 s at speed 1, so a melt takes
  the same time at any size: at most 1.2 s at speed 1. It ends at the first update after
  which every column has fallen out of the render area.
- **Between ticks a column moves linearly** (decided with the user in step 3): it moves at
  every fixed step and is on Doom's curve at every tick. Drawn on whole ticks, a 120 Hz
  game would see it jerk on one step in three or four.
- **The seed is 0 when not given** (decided with the user in step 3): every `melt{}` falls
  the same way, and the engine draws no hidden randomness; a game wanting variety passes its
  own. The delays come from euler's PCG32, with no standard distribution, so a seed falls
  the same way on every platform and standard library.
- **The melt cannot be one grid mesh:** neighbouring columns would share corners and shear
  instead of coming apart. It is one `draw_old` per column (§4.1): the whole column, the
  render area's height, moved down by whole pixels, what leaves the area not drawn.
  Neighbouring columns share their edge as the same float, so no pixel falls between them
  or into both, also where an edge lies on a pixel's centre.
- **The slide moves the whole old picture,** what leaves the area not drawn, so its pixels
  keep together: the part still inside, drawn moved, came to a pixel more or less than the
  edge the new scene uncovered and left a sliver of either (the slide and the melt both
  decided with the user in the step-3 review).
- **`fade_through`'s colour is filled in whole pixels,** as `draw_old` draws: the pixels
  whose centres are in the render area, the ones the old picture covers, with the painter
  state's blend and clip.

### 2.20 Sprites and the camera

RM2, designed with the user 2026-12-17 (render_model.md R62). The sprite design, with its
reasons, is [`sprite_layer_plan.md`](archive/sprite_layer_plan.md) (S1–S19). This section is the
contract.

**Atlases** (`video/atlas/`):

```cpp
atlas sheet = atlas::create(std::move(cpu_atlas), format, filter, producer);  // released when it goes
atlas m_img = load_picture(assets::rotozoom_bmp);              // a one-picture atlas: address(0)
picture_properties p = get_picture_properties(sheet.address(3));   // rect {0, 0, w, h}, pivot
```

- **An atlas is an owner, as a font is** (S1): move-only, converting to `atlas_id` from an
  lvalue only, and `address(i)` refused on a temporary. `register_atlas` and
  `unregister_atlas` are internal. A device reset restores an atlas as before (§3.9).
- **An image carries a pivot** (S3), given to `image_bank_builder::add` with the image,
  top-left by default. `draw_picture` and `draw_sprite` hold an image by it when
  `quad_params::pivot` is unset (§2.13).
- **A sheet image is cut into a bank** (S5): `slice_image(sheet, rects, pivot)` and
  `slice_grid(sheet, grid_params{cell, margin, spacing, count}, pivot)` return an
  `image_bank`, picture *i* with id *i* and the one pivot given. The grid is counted as Tiled
  counts a tileset's: the margin before the first cell only.

**Sprites** (`video/sprite/`):

```cpp
sprite walk = sprite::create(frames, sprite_loop::loop);    // owner; converts to sprite_id
sprite_instance hero{walk};                                  // a copyable value
const sprite_event e = hero.advance(dt);                     // the game advances it, in fixed_update
draw_sprite(pos, hero);                                      // its current frame
draw_sprite(pos, paddle, 7);                                 // a sprite at a frame index
```

- **A sprite is images and timing** (S7): frames `{image address, duration}` and `loop` or
  `once`. The images may lie in any atlas, looked up at each draw: one whose atlas is gone
  fails loudly. A still, `sprite::create(image)`, lasts forever.
- **`sprite_frame_at(sprite, elapsed)`** is the frame shown at a time: from a frame's start up
  to its end, starting again past the duration for `loop` and staying on the last frame for
  `once`. A negative or non-finite time is refused.
- **An instance is a sprite playing** (S10–S14): a copyable value with no default.
  `advance(dt)` carries the leftover time over, may pass several frames, and returns
  `sprite_event` flags. `elapsed()` is the time in the current cycle. A `once` instance
  started at its end reports `finished` on its first advance.
- **`draw_sprite` draws the frame's image as `draw_picture` draws it** (S15), with the same
  `quad_params`, at a `point`, a `render_pos` or a `world_pos`.
- **Order is the scene's** (S16): declared layers for planes, call order for the rest, the
  game's own sort for depth. There is no sprite batch.

**The camera** (`video/painter/camera.hh`), the smallest cut that closes O4 (S18). *Done
2026-12-19* (RM2 step 5):

```cpp
struct camera {
    world_pos target;                        // shown at the centre of the layer drawn
    float     zoom{1.0f};                    // > 1 zooms in; finite and positive
    world_pos parallax_rest;                 // where every parallax plane lines up
    [[nodiscard]] camera with_parallax(float x, float y) const;  // a plane that moves x, y as fast
};

void set_camera(const camera& c);            // painter_state.hh: saved by push_state, one per scene
[[nodiscard]] world_bounds visible_world_bounds(const camera& c);   // what the layer drawn shows
[[nodiscard]] render_pos to_render_coords(world_pos p, const camera& c);   // where c shows p
[[nodiscard]] world_pos to_world_coords(render_pos p, const camera& c);    // the world point at p

set_camera(m_cam);
draw_sprite(world_pos{x, y}, hero);          // through the camera, scaled by its zoom
draw_sprite(point{8, 8}, icon);              // screen space, as before
WITH_STATE() { set_camera(m_cam.with_parallax(0.25f, 0.05f)); draw_mountains(); }
```

- **The position's type decides** (decided with the user, R62): a `world_pos` goes through
  the camera, a `point` or `render_pos` does not. World and HUD can share a layer.
  *Why:* `coordinates.hh` already keeps world and render positions apart, so the type at
  the call says which space is meant. Applied to every call while a camera is set, a HUD
  helper drawn under one would move with the world.
- **A parallax plane is another camera:** `with_parallax(x, y)` moves the target toward
  `parallax_rest`, so a plane at 0.25 scrolls a quarter as fast. The camera knows no map
  types; a map layer's factors are passed in as numbers.
- **The camera's screen is the layer being drawn,** its render size read at the draw.
  A world position becomes a `render_pos`: `(p − target) × zoom + size / 2`. The scale is
  multiplied by the zoom, rotation and flip are untouched, and the painter's snapping then
  applies as to any `render_pos`.
- **`visible_world_bounds`** is the world area the camera shows on the layer being drawn, a
  `world_bounds` (decided with the user 2026-12-19): what a map turns into cells, and what
  a game culls with (`contains`, `intersects`). Turning it into cells is the maps
  milestone's (RM11); the world renderer's cell math is internal until then
  (`src/neutrino/video/world/map_cells.hh`).
- **`to_render_coords(world_pos, camera)` and `to_world_coords(render_pos, camera)`** are the
  projection and its inverse as calls (decided with the user 2026-12-20, "free, camera
  passed"): a HUD label that follows a world object, the world point under the pointer. The
  camera is passed, not read from the painter state, so `fixed_update()` can pick too; the
  size is read as `visible_world_bounds` reads it, the bound layer in `render()`, the render
  size elsewhere. Both check the camera as `visible_world_bounds` does and refuse a result
  that is not finite.
- **`base_scene::world_under(layer_id, render_pos, const camera&)`** picks on a layer
  (decided with the user 2026-12-20, "scene call"): the world point under a render position
  when the world is drawn into a layer with a size of its own, or one its style places
  elsewhere (a split-screen view on its destination). It undoes the layer's style as the
  default compositor draws it (source, destination, flip, scale, rotation, pivot, offset),
  then the camera with the layer's size: `(q − size / 2) / zoom + target`. Nothing off the
  part of the layer drawn, or while a scale of 0 hides it; mesh effects are not undone. A
  scene member, since the layers are the scene's; named `world_under` because a member
  `to_world_coords` would hide the free one. It reads the bound target as the style does,
  so it works in `fixed_update()` and in `render()` outside a layer with its own size.
- **`world_pos` forms:** `draw_sprite` (both forms) and `draw_picture` at a point (RM2);
  since 2026-12-20 the shapes and text too (`primitives.hh`, `draw_lines.hh`,
  `draw_text.hh`): `draw_point`, `draw_line` (and `_aa`, `_thick`, `_dashed`, `_dotted`),
  `draw_arrow`, `draw_cross`, `draw_circle(_fill)`, `draw_rect(_fill)` at a `world_bounds`,
  `draw_line`/`draw_rect` with `line_params`, `draw_polyline`, `fill_polygon` and
  `draw_text`; `draw_triangle(_fill)` since 2026-12-25. Curves, geometry and meshes come when a game asks. The rules, decided with
  the user 2026-12-20:
  - **Shapes scale with the zoom, text does not** ("shapes scale, text not"): sizes, radii,
    head sizes, widths and the line style's lengths are times the zoom, so a world drawn at
    zoom 2 is the world at zoom 1 scaled. Text lands where the camera puts its position, at
    the font's own size, so a label stays readable.
  - **A `world_pos` names a world pixel,** as a `render_pos` names a render pixel: lines run
    through the centres of the world pixels they join; areas (`world_bounds`,
    `fill_polygon`'s corners) are corners, where they land.
  - **One world pixel wide, never under one render pixel** ("zoom wide, ≥ 1 px"): a call
    with no width draws zoom render pixels wide, at least one; up to zoom 1 it is its
    one-pixel render form at the pixels named, past it a wide line (a point a square, a
    rectangle's border a ring inside it, a circle a ring as wide as the zoom). Given widths
    (`draw_line_thick`, arrow and cross thickness, `line_params::width`) are width × zoom
    with the same floor. Flat ends reach the outer edges of the end world pixels, so a
    zoomed line covers them; dotted lines keep their dots on the pixels' centres.
  - **Patterns scale with the zoom** ("scale with zoom"): the line style's dash, gap,
    spacing and offset, and the explicit `draw_line_dashed`/`_dotted` lengths, are times
    the zoom, at least one pixel, so a dashed world line keeps its dashes per world pixel.
  - **`draw_rect` at a `world_bounds` is outline and fill** ("outline and fill"), each with
    and without a colour; an empty area draws nothing.
  - Each call ENFORCEs a camera and a finite position through it, widths and pattern
    lengths positive and finite, and sizes and radii finite and not negative.
- **Triangles** (`primitives.hh`, decided with the user 2026-12-25 for P3.15, olc's
  `DrawTriangle`/`FillTriangle`): `draw_triangle` and `draw_triangle_fill` take three corner
  pixels, as a point, six ints, a `render_pos` or a `world_pos`, each with and without a
  colour, like the circles. The rasterizer (`src/neutrino/video/painter/triangle_raster.cc`) is integer-only, so
  `render_pos` corners round to whole pixels, as a circle's centre does, and a corner that
  is not finite throws.
  - **The fill covers its outline** ("covers its outline"): the outline is the pixels
    nearest the lines between the corner pixels' centres, one a column or one a row, ties
    down or right, the same in any corner order; the fill is each row from its leftmost
    outline pixel to its rightmost, as `draw_rect_fill` and `draw_circle_fill` hold their
    outlines. Each pixel is drawn once, so a translucent colour blends evenly. Unlike
    `fill_polygon`, whose corners are positions.
  - Only the rows on the target are worked out, so a corner far off it costs nothing.
  - **World forms now** ("yes, now"): up to zoom 1 the render triangle at the pixels the
    corners name; past it the triangle's world pixels, each a square zoom render pixels
    across, so a zoomed triangle is the zoom-1 one scaled. The corners are taken in whole
    world pixels from the topmost, leftmost one, which sets the grid.
- **A `world_pos` draw with no camera set fails** (ENFORCE, decided with the user
  2026-12-19, closing render_model.md O16), as a painter call with no scene does. A scene
  starts with none, and pushing a state without one unsets it. *Why:* a forgotten
  `set_camera` cannot pass for a working one.
- **A camera is checked where it enters the state:** `set_camera`, `push_state(s)` and
  `visible_world_bounds` refuse a zoom that is not finite and positive, a target or a rest
  that is not finite; `with_parallax` refuses a factor that is not finite. A draw refuses a
  scale that times the zoom is not finite and positive, and `visible_world_bounds` an area
  too large to be finite.

---

## 3. Internals

Everything below lives in `src/` and is not installed.

### 3.1 Data

A layer is more than a render target: it is an entry in an ordered list. `push_layer` /
`pop_layer` only choose the current entry; the default compositor follows the list.

```cpp
struct layer_entry {                 // one per layer: the base layer first
    layer_settings  settings;        // size, redraw mode, composite (live; read when combining)
    texture_handle  target;          // from the texture allocator; taken at the first push
    bool            pushed{false};   // pushed this frame
};

struct scene_context {                       // one per scene, owned by base_scene
    detail::layer_stack        layers;          // the base layer, then declaration order (§3.4)
    detail::scene_canvas       scene_canvas;    // the result: texture, composite, redraw, drawn
    compositor                 compositor{default_compositor};
    painter_state              state;           // what every draw call reads; the clip included (R48)
    std::vector<painter_state> saves;           // the save stack: one per push_state
};

struct painter_context {                     // one: application_scoped<painter_context>
    painter_state_stack*       scene{nullptr};     // the current scene's state and saves; none outside scenes (R48)
    scene_frame*               frame{nullptr};     // the frame open now; none outside one
    bool                       discards{false};    // the bound target could not be made: draws do nothing (§3.6)
};
```

- **What is current for drawing is one `detail::painter_context`**
  (`video/painter/painter_context.hh`), `application_scoped` (`services/application_scoped.hh`):
  made on first use, destroyed when the application quits, before SDL goes, so each
  application starts with nothing current. It has three axes, each changed by scopes of
  its own: the scene (`painter_state_stack::current_scope`), the frame (`scene_frame`)
  and the bound target — whether it discards, and the painter's clip on it
  (`discard_scope`, `texture::bind()` and its `renderer_target_scope`, which saves what
  the context says of the target bound before it, `detail::target_state`, and puts it
  back). Putting the painter's clip on a target is the context's too; the scene's state
  only holds the clip. A layer push changes the target but not
  the state (R39), so no scope sets more than one axis. The free functions of `painter.hh`
  reach it through `instance()`; anything that may run during or after quit uses
  `maybe()`, which is null then. *Why one object:* what is current is in one place, and
  a scope that ends out of order cannot leave it set for the next application, as file
  statics did. Counters (`draw_failure_count()`, target switches) and settings
  (`pixel_snap`, the test switches) are not current state and stay where they are.
- **The scene manager checks the context when each frame starts and ends**
  (`check_idle()`, in `scenes_manager::render()`, so in `screenshot()` too): no frame is
  open and the bound target does not discard. What is left — a `texture::bind()` scope
  that ended after the failed layer or scene canvas it began in, between frames or later in the
  frame — is reset, logged (rate-limited) and counted in `draw_failure_count()`, and the
  frame draws as usual. *Why not fail:* the check cannot tell which scene left it, and
  failing the frame would pop the top scene. Checked at the start too, because a scope
  can end between frames, in an update. The scene is not checked: one may be current
  around a frame (`screenshot()` from an update), and only the engine's scopes set it.
- **`application_scoped<T>`** is the engine's lifetime for objects that live as long as the
  application (R38). `on_ready()` opens the application scope; `on_quit()` closes it right
  after the scenes and `teardown()`, before the application's own services and SDL, and
  destroys every such object, newest first — so one made by another's constructor is
  destroyed after it. Outside an open scope `instance()` fails ENFORCE, so nothing is made
  after SDL is gone, and the next application gets new objects. Registering for the quit
  is checked under the same lock as closing, so an object made on another thread while
  the scope closes is refused, not left for the next application. Only what benefits uses
  it; the services the application owns directly stay as they are.
- **A scene's context belongs to `base_scene`**, so `declare_layer` works in the scene's
  member initialisers, where layers are declared (§2.10), and the scene's lifetime is its
  layers' and scene canvas's lifetime.
- **`scene` is set by the scene manager around every call into a scene** (R48) —
  enter, exit, update, events, render, the compositor, pause, resume, resize — and is null
  otherwise; painter calls then fail ENFORCE. Making a scene current puts its clip on the
  bound target; nothing else is copied.
- **`detail::scene_canvas`** (`src/neutrino/video/painter/scene_canvas.hh`) owns a scene canvas: its texture
  from the allocator, its blend (set from its scene's flags before each copy, R45), its
  redraw mode (every frame; on demand only in its own tests) and the frame's `drawn` flag.
  It knows its size and the allocator, not scenes, so it is tested alone. It is made with
  its scene; its texture is taken when first needed, and for a frame it may show the base
  layer's texture instead of its own (R41, §3.5). Its frame:
  - `begin_frame(geometry)` takes the geometry of the target the scene manager draws into
    (`detail::target_geometry`: its pixel size and logical presentation, R42), resizes a
    texture it holds, and resets the frame's flags;
  - `bind()` takes the texture at its first bind, sets the target's logical presentation
    on it, and makes it the target while `render()` runs, or the compositor. An
    every-frame scene canvas is cleared at its first bind in the frame;
  - `note_drawn()` is called by whoever draws on it: `scene_frame` calls it for a scene
    without layers whose `render()` returned;
  - `end_frame()` marks the texture drawn if something was, so an on-demand scene canvas no
    longer needs a redraw;
  - `release()` gives the texture back: a hidden scene's every-frame scene canvas, at the start
    of the frame, so the scenes drawn can reuse it.

  `draw_scene_canvases()` copies the scene canvases into the target inside a `detail::pixel_space`
  (§3.4): its logical presentation and clip off, each scene canvas as it is, 1:1, with the
  premultiplied form of the blend its scene's flags give (R45).
  `has_content()` says whether a scene canvas is copied, and whether the scenes above see it in
  `below()`.
- **`detail::scene_frame`** (`src/neutrino/scene/scene_frame.hh`) runs one scene's frame
  around its `render()` and combines its layers in `finish()` (§3.2, R43). The scene
  manager gives it the scene canvases drawn so far, for `below()`.
- **A `layer_id` carries its layer stack's serial** as well as its index (§3.4), so a
  layer of a scene that is not being rendered is rejected.
- **A scene's save stack holds the state pushes only.** The layer pushes are recorded by
  the scene's layer stack (§3.4): a layer push changes where draws go, not the state
  (R39). The save stack is empty between calls into the scene, and the layer pushes
  between frames: a call that ends with a state push left fails, after undoing it; so
  does a frame that ends with a layer push left, and a compositor that leaves a state
  push.

### 3.2 A frame

`application::on_render` (`src/neutrino/application.cc`) calls `render_scene()` and
presents. `scenes_manager::render()` (`src/neutrino/scene/scenes_manager.cc`) plans the
frame (`plan()`: the bottom visible scene, whether it draws straight into the window,
whether its scene canvas covers it), clears the window to black unless that scene canvas will cover
it (`covers_target()`, R44) — late, if it ends with nothing to show, or before the bottom
scene's `render()` if it has no layers and its scene canvas could not be made, so it draws into
the window (§3.6) — and
walks the visible scenes bottom to top. With the painter, after the allocator's
`begin_frame()` (§3.3):

1. Every scene hidden under one with `hides_below` gives back the textures of its
   every-frame scene canvas and layers (R41), first, so the scenes drawn this frame can reuse
   them.
2. For each visible scene:
   1. start the scene canvas's frame: resize its texture if the render size changed, and reset
      its `drawn` flag;
   2. the scene becomes current: the painter takes its context, state included (R48);
   3. a scene without layers binds its scene canvas, taking its texture at the first frame
      (§3.3) and clearing it unless it is redrawn on demand — or, the bottom full-screen
      scene whose scene canvas would only copy it, binds nothing and draws straight into the
      window (R44). In a scene with layers,
      `begin_frame()` on its layer stack resizes the layers if the render size changed,
      resets their `pushed` flags and pushes the base layer; a layer takes its target at
      its first push (§3.4);
   4. call `render()`; if it throws, `abort_frame()` ends every layer push and every
      `push_state()` left, and the scene canvas's binding ends, so the target and state from
      before the scene are back, and the exception goes on: the application ends (R57);
   5. `end_frame()` checks that only the base layer is left pushed and pops it, then gives
      back the targets of the every-frame layers that were not pushed;
   6. if the scene declared layers, combine them (R43): choose the scene canvas's texture
      (R41) — the base layer's, when it can serve as the result, or the scene canvas's own —
      bind it, cleared unless it is redrawn on demand, and run the compositor with the
      default painter state and the scene canvases of the scenes drawn below (`below()`). On
      the base layer's texture, the default compositor does not draw the base layer. A
      compositor that throws is treated like a `render()` that throws; a scene canvas that
      cannot be made skips the compositor;
   7. `mark_drawn()` every handle drawn on this frame: each layer pushed, and the scene canvas if
      anything was drawn on it;
   8. the scene canvas's binding ends, and the scene stops being current.
3. Do the same for the pinned scene, last.
4. Clear the window now if it was not cleared because the bottom scene canvas would cover it,
   and that scene canvas has nothing to show. Draw the scene canvases into the window in that order,
   each as it is, with the blend its scene's flags give. An every-frame scene canvas that had
   nothing drawn on it this frame is not copied, so a hidden pinned scene costs nothing.
5. Present.

`screenshot()` (`<neutrino/video/texture/screenshot.hh>`, R46) runs these steps again into a
texture of the window's size and logical presentation and reads it back opaque, so it
shows what the screen shows. It is called outside any scene's frame, with the window
bound.

### 3.3 Targets and the texture allocator

The texture allocator is the internal owner of the painter's render targets: every layer
target and every scene canvas. It creates them, hands
them out as handles, takes them back when the handles die and keeps them for reuse. It also
keeps each handle's "needs a redraw" flag true to what the texture holds, through resizes,
resets and low memory. *Why one class:* clearing, reuse, loss, resize and device reset are
decided in one place and tested without a scene manager.

**What it owns, and what it does not.** The public ways to make a texture stay (§2.2):
`texture::create`, `from_image` and `adopt`. What they make is not the allocator's.

| Texture | Made by | Owned by | Pooled | After a reset (§3.9) |
|---|---|---|---|---|
| layer targets, scene canvases | `acquire` | the scene context, through a handle | yes | the allocator clears or recreates it and marks it for redraw |
| baked results (`compose()`), streaming textures, any other game texture | `texture::create`, `from_image` | the game | no | recreated in place by the engine, refilled by its producer or restorer (§3.9) |
| sprite and glyph atlas pages | the texture registry (`adopt`, `from_image`) | the registry | no | rebuilt by the atlas's producer, or from its CPU pages (§3.9) |

The simplex picture is a game texture and stays one
([`render_model.md`](render_model.md) R47).

**The renderer.** Every texture, the allocator's included, is made on the application's
renderer. The allocator creates through `texture::create`, which uses it, and takes no
renderer of its own.

- *Why not another renderer:* SDL binds and draws a texture only with the renderer that
  created it, and `bind()`, `compose()`, `to_image()` and `draw_texture()` all use the
  application's. A target made on another renderer would fail at its first use.
- *Why not a renderer per call:* one pool would then hold several renderers' textures and
  could hand one renderer's texture to another; resizes and resets are per renderer too.
- **`texture::adopt` checks it:** a texture created on another renderer fails ENFORCE.
- If neutrino ever drives several renderers, `texture` learns its renderer and each
  renderer gets an allocator of its own. The rules below stay as they are.

```cpp
namespace neutrino::detail {                     // src/, not installed
    struct texture_spec {
        dim   size;
        color clear_color;                       // opaque white for a mod layer, else transparent
    };                                           // ARGB8888, target access, nearest: fixed

    class texture_handle {                       // move-only; a moved-from handle is empty
        public:
            texture_handle() = default;                         // empty
            texture_handle(texture_handle&&) noexcept;
            texture_handle& operator=(texture_handle&&) noexcept; // gives its own back first
            ~texture_handle();                                  // gives the texture back

            [[nodiscard]] const texture& get() const;  // live only, else ENFORCE
            [[nodiscard]] texture& get();              // to draw into it (bind()); live only
            [[nodiscard]] dim size() const;            // {0, 0} when empty or detached
            [[nodiscard]] bool needs_redraw() const;   // false only when live and drawn
            void mark_drawn();                         // its owner has drawn it
            void clear();                              // to its clear colour; flag unchanged
            explicit operator bool() const;            // true only when live
    };

    class texture_allocator {                    // one per renderer, owned by the application
        public:
            [[nodiscard]] texture_handle acquire(const texture_spec&);
            void resize(texture_handle&, dim);
            void drop_pooled(dim);               // destroys the pooled textures of this size
            void trim();                         // destroys every pooled texture
            static void request_trim() noexcept; // any thread: trim at the next begin_frame()
            void begin_frame();                  // runs a requested trim
            [[nodiscard]] pool_stats stats() const;
            void on_targets_reset();
            void on_device_reset();
    };
}

namespace neutrino {
    struct pool_stats {                          // public: texture_pool_stats() (§2.14)
        std::size_t held{0};                     // textures in live handles
        std::size_t pooled{0};                   // textures waiting for reuse
        std::size_t held_bytes{0};               // width × height × 4 per texture
        std::size_t pooled_bytes{0};
        std::size_t created{0};                  // since the application started
        std::size_t reused{0};                   // acquires served from the pool
        std::size_t destroyed{0};
    };
}
```

**Terms.**

- A **held** texture belongs to a live handle. A **pooled** texture was given back and
  waits for reuse, keyed by its size; nothing ever shows a pooled texture, so its contents
  never matter.
- A **slot** is the allocator's record of one handle: its spec, its texture if it has one,
  and its redraw flag.

**Handle states.**

| State | Reached by | `bool` | `size()` | `needs_redraw()` | `get()` |
|---|---|---|---|---|---|
| empty | default construction; being moved from | false | `{0, 0}` | true | ENFORCE |
| live | `acquire`, `resize` or `on_device_reset()` gave it a texture | true | its texture's | its flag | the texture |
| failed | its texture could not be made (*Failure*, below) | false | the size asked for | true | ENFORCE |
| detached | the allocator was destroyed while the handle was live or failed | false | `{0, 0}` | true | ENFORCE |

What each call does in each state:

| Call | empty | live | failed | detached |
|---|---|---|---|---|
| `mark_drawn()` | nothing | clears the flag | nothing: it still needs a redraw | nothing |
| `clear()` | nothing | clears to the spec's colour; the flag is unchanged | nothing | nothing |
| `resize(h, size)` | nothing | a new texture (*Resize*) | tries again at the new size | — (no allocator) |
| destroyed, or assigned over | nothing | its texture goes to the pool | its slot is freed | nothing |
| `on_targets_reset()` | — | cleared, marked for redraw | unchanged | — |
| `on_device_reset()` | — | recreated, cleared, marked for redraw | tried again | — |

*Why only `get()` enforces:* every other call has a harmless answer for a handle without a
texture; `get()` has nothing to return. Callers test the handle first, as the painter does
before drawing into a layer or combining it.

**The spec.**

- **A spec is a size and a clear colour.** Format (ARGB8888), access (target) and filtering
  (nearest) are fixed, so the pool key is the size alone.
- **The clear colour belongs to the handle, not to the texture.** `acquire` clears a reused
  texture to the new handle's colour; `clear()` and the resets use the handle's.
- **A `mod` layer asks for opaque white** (§3.5); every other target for transparent.

**Acquiring.** `acquire(spec, clear = true)`:

1. A size with a zero or negative side gives a failed handle.
2. Otherwise it takes a pooled texture of that size — the one given back last — and counts
   it in `reused`. With none pooled it creates one and counts it in `created`; if SDL
   cannot create it, the handle is failed.
3. It clears the texture to the spec's colour, and the handle needs a redraw. *Why always:*
   a pooled texture holds another scene's pixels, and a new one holds whatever SDL left in
   it; neither may ever be shown. A caller that binds the texture at once may pass
   `clear = false` and clear it as it binds it: `bind_pooled()`, which scene canvases and layers
   use, does, so a texture is bound once, not twice — each bind flushes SDL's command
   queue.

- **A scene canvas is acquired at its scene's first frame.** A scene that was never drawn holds
  nothing.
- **A layer takes its target at its first push**, not at `declare_layer`; a layer never
  pushed holds nothing (§3.4).

**Giving back.**

- **Destroying a live handle gives its texture to the pool**, under its size and uncleared:
  `acquire` clears. Assigning over a handle gives its own texture back first.
- **Moving a handle moves its texture.** The moved-from handle is empty and gives nothing
  back.
- **A failed handle frees its slot; an empty or detached one does nothing.**
- **A scene's handles die with its scene context** when the scene leaves the stack; a
  covered scene keeps them. Pushing and popping a pause menu allocates nothing after the
  first time.
- **An every-frame layer gives its target back** at the end of a frame that did
  not push it, and takes one again at its next push (§3.4).
- **A transition's old picture** is a texture of its own, taken from the pool at the change
  and given back when the transition ends (§2.19); the scene canvas of the old scene goes with its
  scene.

**`needs_redraw()` and `mark_drawn()`.**

- **A handle that needs a redraw holds only its clear colour, or no texture at all.** The
  allocator keeps this true: it clears the texture everywhere it sets the flag — `acquire`,
  `resize`, `on_targets_reset()`, `on_device_reset()`.
- **Only the allocator sets `needs_redraw`; only `mark_drawn()` clears it, and only on a
  live handle.** An empty, failed or detached handle always needs a redraw.
- **Only the painter calls `mark_drawn()`**, at the end of a scene's frame (§3.2, step
  1.7), on each handle drawn on in that frame: every layer pushed, and the scene canvas if
  anything was drawn on it. *Why at the end of the frame:* `needs_redraw(id)` then gives
  one answer for the whole frame (§2.5).
- **The painter reports it** through `needs_redraw(id)`, for
  on-demand layers and scene canvases; for the others it answers `false`.
- **`has_content(id)` is `pushed || (on_demand && !needs_redraw())`**: an on-demand layer
  that needs a redraw and was not pushed is not combined.
- **`clear()` leaves `needs_redraw()` as it is.** A cleared layer counts as drawn when the
  frame that pushed it ends, like any other.

**Resize.**

- **When the render size changes, the painter resizes its scene canvas and every layer without a
  `size` of its own**, at its next frame (§3.4). A layer with its own size keeps its
  texture and its contents.
- **`resize(handle, size)` on a live handle:**
  - at the same size it does nothing; the texture keeps its contents and its flag;
  - at another size it destroys the old texture — not pooled — before taking the new one
    the way `acquire` does: pooled at the new size, or created. The new texture is cleared
    and the handle needs a redraw. *Why destroy first:* the old pixels are lost either way,
    and the peak is one texture instead of two;
  - if the new texture cannot be made, the handle is failed at the new size.
- **On a failed handle it tries again at the new size; on an empty one it does nothing.** A
  layer that was never drawn takes the new size when the painter acquires it.
- **Why the old texture is not pooled:** pooling it would keep a set of textures for every
  size the window has had.
- **The pooled textures of the window's old pixel size are destroyed too**
  (`drop_pooled(old_size)`), by the application after the first frame at the new size:
  those of a pause menu closed before the resize, and those given back during that frame
  by a scene popped or hidden before it was drawn at the new size. The pixel size, not
  `render_size()`: scene canvases and layers take the window's pixel size (R42), which changes
  under a fixed logical size too.
  *Why:* they would be reused only if the window came back to exactly that size. Pooled
  textures of other sizes stay.

**Resets** (§3.9).

- **`on_targets_reset()`** clears every live handle's texture and marks it as needing a
  redraw. Failed handles already need one. The pool is left alone: pooled contents never
  matter.
- **`on_device_reset()`** destroys the pool first, then recreates every live and failed
  handle's texture in place, at its size, cleared and needing a redraw; a texture that
  cannot be made leaves its handle failed. *Why in place:* the scene contexts' handles
  stay valid, so nothing has to find and replace them.

**Leaving the pool.** A pooled texture is reused by `acquire` or `resize` for its size, or
destroyed:

- after the first frame at a new window pixel size, if it has the old one (above);
- when the system is low on memory (below);
- on `trim_texture_pool()`;
- on a device reset;
- when the allocator is destroyed.

Nothing else evicts it: there is no age or budget policy (O15). Using the pool does not
make it grow. A texture is created only when none of its size is pooled, so the textures
of one size, held and pooled, never outnumber the most of that size that were held at
once. Only many different sizes make it grow: the render size is handled above, and layers
with a `size` of their own are the game's choice.

**Low memory.**

- **On `SDL_EVENT_LOW_MEMORY` the pool is trimmed.** iOS sends it from
  `applicationDidReceiveMemoryWarning`, Android from `onTrimMemory` (`SDL_events.h:96`).
  *Why only the pool:* held textures are in use; pooled ones can be given back at the cost
  of creating a texture at a later push.
- **The trim waits for the next frame.** SDL dispatches this event at once
  (`SDL_main_callbacks.c:32`), from whatever thread pushed it (`SDL_main.h:404`), and
  `SDL_DestroyTexture` may only be called on the main thread (`SDL_render.h:2623`). The
  event handler calls `request_trim()`, which only sets an atomic flag; `begin_frame()`,
  at the start of `application::on_render`, runs the trim.
- **The flag lives outside the allocator** — `request_trim()` is static. *Why:* the event
  can arrive while `on_quit()` is destroying the allocator; a handler that looked the
  allocator up and called it could reach an object being destroyed. Setting a flag that
  outlives every allocator touches nothing that goes away. A new allocator clears it: a
  request from before it, or from the last application's shutdown, is not about its pool.
- **`begin_frame()` does nothing else.** Evicting by age (O15) would count frames there.

**Failure.** A texture cannot be made when its size has a zero or negative side, or when
SDL refuses to create it. `acquire`, `resize` and `on_device_reset()` then log it, count
it in `draw_failure_count()` (§2.15) and leave the handle failed. A failed handle always
needs a redraw; drawing into it and combining it do nothing; the next `resize` or device
reset tries again.

**Threads.** Everything runs on the main thread except `request_trim()`, which only sets an
atomic flag outside the allocator. Nothing else locks.

**Ownership and lifetime.**

- **The allocator is `application_scoped`** (§3.1, R38), reached internally with
  `require_texture_allocator()` and `maybe_texture_allocator()`. It is never a plain
  static, whose destruction order nobody controls.
- **It is made in `on_ready()`**, once the renderer is published and before the first
  scene enters — early, so it is destroyed after anything made later that may hold its
  handles.
- **It is destroyed in `on_quit()`, when the application scope closes**: after `finish()`
  has emptied the scene stack and `teardown()` has run, and before the resource caches and
  `game_application::on_quit()`. *Why there, not in the application's destructor:* right
  after `on_quit()`, sdlpp's quit callback releases the window and its renderer and calls
  `SDL_Quit`. With the renderer goes every texture made on it, long before the
  application's members are destroyed.
- **Destroying the allocator frees every texture**, pooled or held, and detaches the live
  and failed handles: a detached handle is empty and its destructor does nothing. *Why:* a
  scene that outlives the application, or a handle in a static, is harmless.
- **A handle holds a slot number and looks the allocator up** with
  `maybe_texture_allocator()`, which reads null once the allocator is gone, so a handle
  finds that out without touching freed memory.

**Invariants.** The allocator's tests (RM1) check them after every operation:

- every texture the allocator made is in exactly one place: a live handle or the pool;
- `created − destroyed = held + pooled`;
- a live handle's texture has the handle's size;
- a live handle that needs a redraw holds only its clear colour;
- the textures of one size, held and pooled, never outnumber the most of that size that
  were held at once.

**Statistics.** `texture_pool_stats()` and `trim_texture_pool()` (§2.14) forward to the
application's allocator. The byte counts assume four bytes a pixel; the driver may pad.

### 3.4 The layer stack

One scene's layers live in an internal `detail::layer_stack`, part of its scene context:
their settings, their targets from the texture allocator, the frame's flags and the
record of the layer pushes. A layer push changes where draws go, not how: it does not
touch the painter state, whose saves are the painter's own (§2.4, R39).

```cpp
namespace neutrino::detail {
    class layer_stack {
        public:
            explicit layer_stack(target_geometry);       // what its layers mirror (R42)

            // the scene's layer calls (§2.5)
            layer_id declare(const layer_settings& = {}); // the first also makes the base layer
            layer_id base_layer() const;                 // internal: the scene never names it (R45)
            layer_style& style(layer_id);                // base_scene::style_of() forwards here
            bool needs_redraw(layer_id) const;           // false for an every-frame layer

            // push_layer, pop_layer and clear() on the scene being rendered
            void push(layer_id);                         // take the target, bind it, clear at the first push
            void pop();
            const texture* target(layer_id) const;       // the layer's texture; null if it has none
            void clear_current();                        // the newest push, to its clear colour

            // around render() (§3.2)
            void begin_frame(const target_geometry&);    // resize, reset the flags, push the base layer
            void end_frame();                            // pop the base layer, give unused targets back
            void abort_frame() noexcept;                 // render() threw: end every push

            // combining (§2.9, R43): scene_frame runs it, composition reaches it
            void begin_combine();                        // pushing and declaring fail until end_combine()
            void end_combine() noexcept;
            bool combining() const noexcept;
            std::span<const layer_id> layers() const;    // the base layer, then declaration order
            bool has_content(layer_id) const;            // a texture, and pushed || (on_demand && !needs_redraw)
            void draw_layer(layer_id, const layer_style&);
            void draw_layers(layer_id first, layer_id last);
            void mark_drawn();                           // every layer pushed this frame, after combining

            // inspection (§2.14)
            layer_info info(layer_id) const;
        private:
            struct push_entry {
                std::size_t                          layer;   // its index in m_layers
                std::optional<renderer_target_scope> target;  // ending it binds the previous target; none for a failed layer
                bool                                 frame;   // begin_frame()'s push of the base layer
            };
            std::vector<layer_entry> m_layers;           // the base layer, then declaration order (§3.1)
            std::vector<layer_id>    m_ids;              // for layers()
            std::vector<push_entry>  m_stack;            // back() is the current layer
            target_geometry          m_geometry;         // what the layers without a size mirror
            std::uint32_t            m_serial;           // carried by every layer_id
            bool                     m_combining;        // between begin_combine() and end_combine()
    };
}
```

**In a scene without layers every hook does nothing**: no base layer is pushed, nothing is
combined, and drawing goes onto the scene canvas as today.

**Identity.** A `layer_id` holds the serial of the stack that declared it and the layer's
index, which is also its place in the declaration order. Each stack takes the next value
of a global counter when it is made, and every call checks both. *Why a serial, not a
pointer to the stack:* a destroyed scene's memory can be reused by a new one, and an old
id would then match. `layer_id{}` names no layer.

**Declaring.** The first `declare` makes the base layer, at index 0, before the declared
one: at the stack's size, redrawn every frame, with the default style, which nothing
changes (R45).
`declare` appends and takes no texture. It is allowed at any time except while combining.

**Pushing.** `push(id)`:

1. checks that `id` is a layer of this stack;
2. takes a target from the allocator if the layer holds none, at its own `size` or the
   stack's — the render size until the stack has one — cleared to the layer's clear
   colour: opaque white for a `mod` layer, transparent for any other (§2.8). A held
   texture takes the clear colour of the layer's blend now, for its later refills: the
   blend is live and may have become `mod` or stopped being it. A failed handle is not
   empty and is not retried here (§3.3). Steps 2 and 3 are `detail::bind_pooled()`, which
   a scene canvas's bind uses too;
3. binds it with `texture::bind()`, clearing it again if this is its first push in the
   frame and its redraw mode is `every_frame`, unless the texture was taken in step 2,
   which came cleared. A failed layer binds nothing, and drawing into it does nothing
   (§3.6);
4. marks the layer pushed this frame and appends a push entry.

`pop()`:

1. checks that something is pushed — `begin_frame()`'s push of the base layer does not
   count — and that the bound target is still the layer's texture: a `texture::bind()`
   scope of the game's that outlives the layer fails here, instead of leaving the wrong
   target bound;
2. ends the entry's binding, which binds the previous target again: the layer below it,
   or the canvas.

- **Pushing the base layer** makes it current again over the layers pushed above it; it
  was cleared at its first push, at the start of the frame.
- **The painter state is not touched** (R39). A helper that changes the colour inside a
  layer and wants the change undone wraps it in `scoped_state()`. A layer push and a
  state push may be popped in any order relative to each other: each stack restores only
  its own — the state, or the target.
- **The clip follows the painter.** SDL keeps a clip per target, so the painter applies
  its clip to whichever target is bound: after every `texture::bind()` and at the end of
  every `renderer_target_scope`, and so after layer pushes and pops. Without a painter
  clip (R39, amended 2026-11-22):
  - a texture just bound gets none, so a pooled one never keeps its last owner's;
  - a target bound again when a scope ends keeps its own clip — one a UI backend set
    straight on the renderer — unless the painter had a clip when the scope began, which
    the target held and which is now gone, so it is cleared;
  - `push_state` / `pop_state` touch the target's clip only when the painter's changes;
  - a `pixel_space` (combining, the copy into the window) puts the target's clip back as
    it was.
- **Coordinates.** SDL keeps the viewport and scale per target, and logical presentation
  applies only to the window, so inside a layer the coordinates are its own pixels: render
  coordinates for a layer at the scene's size.
- **A failed layer** — its target could not be made (§3.3) — is pushed like any other,
  with nothing bound, and drawing into it does nothing (§3.6): the target below it is
  left as it was. Popping it checks that the target still discards, as popping any other
  layer checks that its texture is still bound.

**The frame**, around `render()` (§3.2):

- **`begin_frame(size)`** resizes every layer without a `size` of its own if `size` is
  not the stack's (`resize`, §3.3), resets every layer's `pushed` flag, and pushes the
  base layer, cleared, as the frame's own entry. ENFORCE: no frame is open.
- **`end_frame()`** checks that only the frame's entry is left — a frame ending with
  another layer pushed ends every push as `abort_frame()` does and fails ENFORCE, naming
  it — pops it, and gives back the target of each every-frame layer that was not pushed.
  An on-demand layer keeps its target; so does a failed one.
- **`abort_frame()`**, when `render()` throws, ends every push from the back, so the
  target bound before the frame is bound again before the scene is popped. It checks
  nothing and never throws.
- **Combining** is done by `scene_frame::finish()`, after `end_frame()` (R43):
  `begin_combine()`, the scene canvas bound, the scene's compositor run with a `composition`
  over the stack and the default painter state, `end_combine()` however it ends, then
  `mark_drawn()`. Marking after the compositor keeps `has_content()` and `needs_redraw()`
  one answer for the frame.
- **Phases.** The stack is idle, drawing (from `begin_frame()` to `end_frame()`) or
  combining. Pushing or declaring while combining fails ENFORCE; so does `draw_layer`
  outside combining.

**Resizing waits for the next frame.** `begin_frame()` compares sizes, so a scene's layers
are resized when it is next drawn. *Why:* the scene manager's resize notice reaches only
the top scene and the pinned scene; a scene further down, hidden or not, takes the new
size when it is drawn again. The pooled textures of the window's old pixel size are
dropped once, by the application (`drop_pooled`, §3.3), not by each stack.

**When a layer holds a texture.**

- **It takes one at its first push**, not at `declare`. A layer never pushed holds
  nothing.
- **An on-demand layer keeps it** until the stack is destroyed; a resize or a device reset
  replaces it in place (§3.3). A change of the logical presentation at the same pixel size
  clears it and marks it for a redraw (`texture_handle::invalidate()`): what it held was
  drawn under another mapping of render space.
- **An every-frame layer gives it back** at the end of a frame that did not push it, and
  takes one again at its next push — usually the same texture, from the pool. A layer
  pushed every frame keeps it. *Why:* an occasional layer — a damage flash — costs nothing
  between uses, and a low-memory trim can free its texture.
- **The base layer** is pushed every frame, so it keeps its texture.
- **A scene hidden under one with `hides_below`** gives back the textures of its
  every-frame layers, the base layer's included, at the start of each frame it is not
  drawn, as it does its every-frame scene canvas's (R41). Its on-demand layers keep theirs.
- **Destroying the stack** gives every texture back.

**Combining a layer.** `draw_layer(id, settings)` does nothing for a layer without
content; otherwise it is one texture copy onto the bound scene canvas
(`detail::draw_composited`, `src/neutrino/video/painter/composite_draw.hh`), inside a
`detail::pixel_space`: the scene canvas's logical presentation and clip are off while it lasts,
and it maps render units onto the scene canvas's pixels (R43).

| Setting | Becomes |
|---|---|
| `source` | the source rectangle: in render units mapped to pixels for a layer that mirrors the scene canvas, in its own pixels for one with a `size`; the whole layer when unset |
| `destination` | the rectangle drawn onto, in render units mapped to pixels; unset: the layer in place — 1:1 for a layer that mirrors the scene canvas, stretched over the render area for one with its own `size` |
| `scale`, `pivot` | that rectangle scaled per axis about the pivot (unset: its centre); 0 draws nothing |
| `rotation_degrees`, `pivot`, `flip` | `copy_ex`'s rotation, centre and flip; `diagonal` fails ENFORCE (R35) |
| `offset` | added last, in render units mapped to pixels |
| `tint`, `opacity` | colour modulation `tint × opacity`, alpha modulation `opacity` (§2.8) |
| `blend` | its premultiplied form (§2.8), set on the texture at every combine |

- *Why the blend mode is set every time:* the texture comes from the pool, and its
  previous owner may have left another one on it.
- `effects` and `grid` combine the layer through a mesh, after the flat fields (RM5,
  §2.19).

**What is checked** (ENFORCE, §2.15): pushing a layer of another stack, or `layer_id{}`;
`pop` with nothing pushed, or when the bound target is not the layer's; a frame ending
with a layer still pushed; `begin_frame()` with a frame open; pushing or declaring while
combining; `draw_layer` outside combining; a diagonal flip, a non-finite rotation, or a
scale that is not finite or is negative; `base_layer()` before any layer is declared.
`push_layer` with no scene being rendered is the painter's check (`layer_ops.cc`).

### 3.5 Combining

For each layer the compositor draws, and for each scene canvas drawn into the window:

- the SDL blend mode is the premultiplied form of the composite `blend` (§2.8);
- colour modulation is `tint × opacity`, alpha modulation is `opacity`;
- flat transforms place the texture as one quad with the placement rules of §2.13;
- effects draw it through a mesh (§4.2);
- the texture is scaled from its size to the destination's.

Both go through `src/neutrino/video/painter/composite_draw.hh`: `pixel_space`, and
`draw_composited()` with every flat setting and the alpha rules (`premultiplied()`,
`apply_style_modulation()`). A scene canvas is drawn as a layer that mirrors the target, with
only a blend.

A `mod` layer is cleared to opaque white at its first push; every other layer and every
scene canvas to transparent. For a layer, `layer_stack::draw_layer` does all of this (§3.4).

**The base layer's texture as the scene canvas** (R41, built 2026-11-22). Combining a scene
with layers first chooses the scene canvas's texture for the frame. The base layer's texture
serves when the compositor is the default one and the scene canvas is redrawn every frame; the
base layer's style is the identity then — it always is, since nothing can change it
(R45), and the check stays: opacity 1, a white tint, no offset, scale, rotation, flip,
`source` or `destination`; a blend of `none` or `blend`, not `add`, which keeps the
target's alpha. Drawing the base layer onto a
cleared transparent scene canvas would then copy it exactly, so the copy is skipped: the
declared layers are drawn straight onto the base layer's texture, which the scene canvas shows
until the scene's next frame (`scene_canvas::share()`, `layer_stack::bind_base()` and
`draw_declared()`). Otherwise the scene canvas takes its own texture from the pool, cleared, and
gives it back at the first frame where sharing is possible again. A test switch
(`detail::shortcuts().base_layer_as_canvas`) turns sharing off, so the tests check that
both paths give the same pixels.

**The bottom full-screen scene straight into the window** (R44). When the lowest visible
scene has `hides_below`, no layers, an every-frame scene canvas with identity settings, and no
scene above runs a compositor of its own, `scenes_manager::plan()` has it drawn straight
into the window (`scene_frame` with `frame_target::bound_target`): its scene canvas gives its
texture back and shows nothing. Otherwise a full-screen scene canvas, copied with
`none` in place, covers the window, so the scene manager does not clear it
(`covers_target()`), unless the scene canvas ends the frame with nothing to show, or the scene
has no layers, its scene canvas could not be made and its `render()` draws into the window
(§3.6).
`detail::shortcuts().bottom_scene_into_target` turns the first off. With the default
compositor the layers are drawn with the presentation and clip turned off once for all of
them (`layer_stack::draw_all()`, `draw_declared()`).

### 3.6 Render state

- **Each draw call sets the SDL state it uses** from the current scene's painter state,
  and assumes nothing about what the previous call left (R48): a primitive its colour
  and blend, `draw_line` its line style too, a textured draw the blend in the form its
  source's alpha mode needs (§2.8). The target and the clip are set when a target is
  bound. The renderer's own colour, blend and line style are scratch. *Why:* no state
  leaks between helpers, layers or scenes.
- **A texture's colour and alpha modulation are restored after the call** (as `tint_scope`
  does in `painter/draw_common.cc` today), so a texture always rests at white and opaque.
- **`texture::bind()` inside a layer** pushes the texture as a temporary target; when its
  scope ends, the layer's target is bound again.
- **Drawing into a layer or scene canvas whose texture cannot be made does nothing** (R48,
  amended 2026-11-23). The painter knows the bound target discards: binding a failed
  layer or scene canvas sets it, and the target scopes put it back as they end, so a
  `texture::bind()` inside a failed layer draws into its texture and the layer discards
  again after. Draw calls check their arguments and the scene as always, then submit
  nothing, so a wrong argument fails there too; `clear()` clears nothing. The failure is
  counted once, when the texture is refused; drawing into the target is no failure.
  *Why not a 1×1 target to draw into instead:* every draw goes through the painter (R48),
  so the painter can skip it; a texture would need its own lifetime, reset handling and a
  fallback for when it cannot be made, and SDL would still process every draw. What is
  drawn straight through `native()` reaches the target below; a UI backend that draws
  that way would check the same flag (RM8).
  - **The exception: the bottom scene without layers.** Its scene canvas could not be made, so
    its `render()` draws straight into the window, cleared first. Its picture is the first
    there, so this gives what its scene canvas would (`frame_target::canvas_or_bound_target`).
    Any other scene's drawing would land under the scenes below it, copied in later, or be
    overwritten by them, and a failed base layer's would be overwritten by its own scene canvas:
    those discard.
- **Outside scenes there is no painter state:** painter calls fail (R48). The scene
  manager's own drawing — the scene canvases into the window, the frame's clear, the copies
  that combine layers — is below the painter and sets SDL directly.
- **The core is today's `painter/draw_common.cc` and `world/draw_sheet_sprite.cc`:** `resolve_visual` (address → page and rectangle), quad
  placement including the diagonal path, line and rectangle tessellation, pixel snapping.

### 3.7 Backend

- **SDL_Renderer** through `sdlpp::renderer`. Moving to SDL_Renderer on the GPU backend or
  to raw SDL_GPU changes only this level.
- **No batching of our own.** SDL already merges consecutive same-texture draws on every
  hardware backend (`gpu/SDL_render_gpu.c:1287` and the same loop in the GL, GLES2, D3D,
  D3D11, D3D12 and Vulkan backends); copies are queued as geometry (`SDL_render.c:4047`)
  and a texture's colour modulation becomes vertex colour, so differently tinted quads still
  merge. Merging into one `render_geometry` call ourselves would hurt the software renderer:
  it splits geometry back into per-quad copies (`SDL_render.c:4958`), sends rotated quads
  through the triangle rasteriser instead of `copy_ex`'s rotation, and leaves the page's
  colour and alpha modulation at the last vertex colour (`SDL_render.c:5203`).
- **Target switches flush.** `SDL_SetRenderTarget` sends SDL's queued commands to the GPU
  (`SDL_render.c:2797`); on mobile GPUs it also writes the previous target's tiles to
  memory.
- **Textures in use stay safe.** SDL flushes its queue before a texture that queued
  commands use is changed or destroyed (`SDL_render.c:340`).

### 3.8 Cost

One layer costs one clear and one full-size blend per frame, and two target switches,
each of which flushes SDL's command queue; one visible scene costs one copy of its scene canvas
into the window. A scene with layers also pays for its base layer, drawn on or not
(§2.5); while the base layer is shown as it is, its texture is the scene canvas, so the scene
pays for no scene canvas texture and no extra copy (R41). The bottom full-screen scene without
layers costs what it did before scene canvases: it draws straight into the window (R44). A
full-screen scene that goes through its scene canvas covers the window, so the window's clear
is skipped. A scene hidden under one with `hides_below` holds no every-frame texture.

| Size | GPU memory per layer | Software renderer, extra per layer per frame |
|---|---|---|
| 320×200 (KE) | 250 KB | 0.2 ms |
| 640×360 | 0.9 MB | 0.6–0.8 ms |
| 1280×720 | 3.7 MB | 2.5–3.0 ms |
| 1920×1080 | 8.3 MB | 5.7–6.8 ms |

On a desktop GPU this is negligible: five 1080p layers at 60 fps move about 10 GB/s, a few
percent of a discrete GPU's bandwidth. On the software renderer at output resolution it is
not (five 1080p layers ≈ 30 ms); the tests use small sizes.

### 3.9 Device reset

| SDL event | Meaning | Response |
|---|---|---|
| `SDL_EVENT_RENDER_TARGETS_RESET` | render targets lost their contents | `on_targets_reset()` (§3.3): every layer and scene canvas cleared and marked for redraw, so on-demand layers and on-demand scene canvases report it; layers drawn every frame are redrawn anyway. Every other target texture is refilled by its restorer; the simplex screen keeps its pixels |
| `SDL_EVENT_RENDER_DEVICE_RESET` | every texture must be recreated | `on_device_reset()` (§3.3): the pool destroyed, every layer and scene canvas texture recreated in place, cleared and marked for redraw. Every registered atlas rebuilt and uploaded again in place. Every other texture recreated in place, empty, then refilled (below) |
| `SDL_EVENT_RENDER_DEVICE_LOST` | the device is gone | the application ends with an error |

SDL3 sends them from: D3D11, D3D12 and Vulkan when the GPU driver resets or the GPU goes
(device reset, or device lost if it cannot recover); Android's GLES when the GL context cannot
be restored on resume (device reset); D3D9 on every window resize, fullscreen toggle and vsync
change (targets reset; its other textures survive). OpenGL, Metal and the software renderer
send none.

**What restores what.** The painter records nothing, so the owner of each texture says how
to rebuild it, when it is made:

| Texture | Restored by |
|---|---|
| layer targets, scene canvases | the texture allocator: cleared, marked for redraw; an on-demand layer's owner draws it again when `needs_redraw()` says so |
| an uploaded atlas | its **producer**, `std::function<image_atlas()>` given to `atlas::create`, which rebuilds the CPU atlas; under `cpu_images`, the CPU pages the registry kept |
| a `fixed` texture | its producer, `std::function<image()>` given to `from_image`; under `cpu_images`, the image it was made from; an adopted one (`adopt`) is lost: there is no image |
| a `target` texture | its restorer, `on_lost(std::function<void(texture&)>)`, called with the texture recreated empty |
| a `streaming` texture | its restorer if it has one; without one it stays empty: its owner refills it every frame |
| the simplex screen | its texture made again and its pixels, which live on the CPU, uploaded again |

- **A producer gives back the same thing.** An atlas producer returns the same pages and
  placements, so every address into the atlas stays valid; a fixed texture's producer an
  image of the same size. A producer that returns something else, or throws, loses its
  texture. Only the pixels count: every texture made from an image rests untinted, whatever
  colour or alpha modulation the image carries (SDL would copy it onto the texture).
- **Producers and restorers are game code.** One may make or drop textures and register or
  unregister atlases, its own too; the reset takes what it restores first, runs a copy of
  each producer and restorer, and looks its texture or atlas up again after it. What is made
  meanwhile is made on the new device and not restored; what is dropped is skipped.
- **A restorer draws with a painter state of its own, the defaults.** The reset is handled
  outside every scene, and painter calls need one current (R48), so the engine makes a fresh
  state current for each restorer: default colour, `blend`, no clip, solid lines. What a
  restorer sets stays with it: neither the next restorer nor a scene current around the
  reset sees it. A push it leaves is undone and fails, which loses its texture, as a scene's
  call that leaves one fails. *Fixed 2026-12-14:* restorers ran with no state current, so
  any draw in one failed and lost its texture.
- **The engine's loaders supply their own producers:** `load_picture(path)` reads the file
  again, `load_picture(bytes)` keeps a copy of the encoded bytes, a font rebuilds its glyph
  atlas from the RGBA copy of its pages it keeps for `render_text`. Sprite sets, sprite
  sheets and tilesets have none until the sprite refactor: games that use them run with
  `cpu_images`.
- **The texture loss policy** (`application_config::texture_loss`, R54) says what a loss
  costs:

  | `texture_loss_policy` | Meaning |
  |---|---|
  | `producers` (default) | textures are restored as above; one that cannot be is lost |
  | `cpu_images` | the same, but the engine keeps a CPU copy of every atlas and fixed texture that has no producer, and restores from it; a target texture still needs its restorer, and an adopted fixed texture is still lost |
  | `abend` | any of the three events ends the application, producers or not |

- **A lost texture ends the application.** The handler throws; SDL stops the application
  with `SDL_APP_FAILURE` after an orderly shutdown (`teardown()`, destructors). The message
  names each lost texture and where it was made: the factories (`texture::create`,
  `from_image`, `adopt`, `atlas::create`) record their caller's `std::source_location`.
  *Why not go on:* a lost texture draws nothing or garbage; a game that did not say how to
  rebuild it should fail loudly, where the cause can be read, not show a broken picture.
- **Restoring happens in the event handler**, on the main thread, before the next frame.
  Producers may be slow (decoding, rasterising); a reset is rare.

### 3.10 From today's code

| Today | Becomes |
|---|---|
| `painter.hh` / `painter/*.cc`: immediate drawing; colour and blend are global SDL_Renderer state | the same calls on the one painter, with the current scene's state; none outside scenes (R48) |
| `application::on_render`: clear → `render_scene()` → present | each scene's context in use during its `render()`, its compositor after it, scene canvases into the window |
| `scenes_manager`: one stack, the pinned scene, `passes_input`, fixed flags and pausing by change of state (RM10) | a scene context per scene |
| simplex adapter: a persistent CPU screen, uploaded when it changed (2026-12-26) | unchanged (R47) |
| `texture` (`target` access), `bind()` / `compose()`, `renderer_target_scope` | unchanged; `bind()` cooperates with the layer stack |
| render targets created wherever they are needed; nothing reuses them | layer targets and scene canvases from the internal `texture_allocator` (§3.3) |
| `blend_mode`: neutrino's own enum, mapped to SDL's internally (R34); the presets; each texture its own blend | the painter's blend for every draw, five operations, SDL's form from the source's alpha mode (R49); `custom_blend` deferred (R48) |
| `get_renderer()` and `get_window()` public (`application.hh`, `device.hh`) | `get_renderer()` public, the escape hatch; `get_window()` internal, `window.hh` and `input/mouse_pointer.hh` instead (RM12, built 2026-12-20) |
| `sprite_draw_params`: no tint, crop or fit | `quad_params` and `draw_picture` (done, RM1 step 6); `sprite_draw_params` stays with the old sprite layer |
| `world_compositor`, `render_layer`, `layer_view`, `texture_layer`, `sprite_batch` | deleted in RM2 (§2.20): order is the scene's, the camera is painter state |
| `world_renderer` | draws from atlases and sprites, a map layer at a time, in RM11 |
| `register_atlas` / `unregister_atlas` public; CPU pages dropped after upload | `atlas`, an owner (RM2 step 1), the two calls internal; atlases rebuilt by their producers, or from CPU pages under `cpu_images` (RM6) |
| the allocator handles the two reset events; nothing else does | §3.9 (RM6) |
| lib_sdlpp `simplex::sprite_mesh` and `mesh_effect`s | `mesh` and effects in neutrino (RM4) |

---

## 4. Effects

### 4.1 Kinds of effect

"Effect" is not a painter concept. Every effect is one of these:

| Kind | Example | Expressed as |
|---|---|---|
| primitive with animated parameters | brix's laser and cursor | a producer drawing geometry |
| deformed picture | a waving flag, a 3-D card flip | `draw_mesh` on an atlas picture |
| whole-layer transform or deformation | brix's board rotation, an underwater wobble, screen shake | the layer's style, or a texture made with `compose()` drawn through a mesh |
| part of a layer | heat haze over a fire, a ripple | a mesh over part of a layer's texture, drawn by a compositor |
| transition over the finished picture | Doom melt, crossfade, wipe | the window's last frame before the change, drawn over the new scene by a transition given to the stack call (§2.19) |
| many short-lived quads | particles, sparks | a producer drawing quads |
| per-pixel shader effect | distortion, bloom, lighting | needs a GPU backend; not covered |

- **The Doom melt** cuts the old frame into columns (2 px wide at 320) that start falling
  after random, neighbour-correlated delays; each frame, each column is a quad from the old
  picture moved down. It cannot be one grid mesh — neighbouring columns would share vertices
  and shear instead of separating — so it is N quads with a source rect each, which is why
  a quad's source may be a texture and a rect.
- **brix's board rotation** today reads the board back from the GPU and builds a new
  texture before projecting it. Here the board is a layer (or a texture made with
  `compose()`) drawn through `rotate_3d`, with no CPU round trip.
- **Effects that run over many frames** (a melt, a transition) keep their own state on the
  scene's clock; the painter only draws their current geometry.

### 4.2 Meshes

*Designed 2026-12-15* in §2.18 (render_model.md R60). The notes below are where it started;
as designed there is no `mesh` object (each `draw_mesh` call lays its grid), effects are
function objects on a grid of vertices, and the scene owns their values.

Meshes come from lib_sdlpp's `simplex` (`include/simplex/mesh.hh`, `effects.hh`):

- **`sprite_mesh`**, renamed **`mesh`** — a quad subdivided into `cols × rows` cells
  (position, colour, uv) laid out over a destination rect and a source region.
- **`mesh_effect`s** — `wave_horizontal` / `wave_vertical`, `skew_horizontal` /
  `skew_vertical`, `perspective`, `pinch_punch`, `rotate_3d` (pitch, yaw, roll, pivot,
  perspective factor).

A mesh is a producer of textured geometry: `draw_mesh(mesh, source, …)` draws it on the
current layer. The source is an `atlas_address` (resolved at the call to page and
placement) or a texture — a layer, a scene canvas — so the same effects work on one picture, on a
layer when it is combined, and on a whole frame.

Changes in the port:

- **Subdivide.** `SDL_RenderGeometry` interpolates uv affinely per triangle; a 1×1 quad
  under `rotate_3d` or `perspective` shows the diagonal seam. A grid (9×9 by default) hides it.
  Plain 2-D rotation, scale and flip stay single quads.
- **Draw through the painter**, not `sprite_mesh::render(renderer, texture)`.
- **Resolve against the page.** `layout_rect(atlas, frame)` normalises uv against the whole
  texture; with multi-page atlases it must use the resolved page and placement.
- **Vertex colour from tint and alpha.** It is hard-coded white in `layout_rect_impl`;
  fades and pulses need it.
- **Effect order is part of the API** (an ordered list per mesh): effects deform positions
  in sequence, and "wave then rotate" differs from "rotate then wave".
- **Effects run on the scene's clock**, like animations.

---

## 5. Milestones

Each milestone lands green; each numbered step inside RM1 is committed on its own. The RM
numbers match `render_model.md`, `font_plan.md` and `sprite_layer_plan.md`.

```
RM1 ──► RM2 ──► RM11
 │
 ├────► RM3 ──► RM4 ──► RM5
 │       │
 └────► RM6 ──► RM7 ──► RM8 (also needs RM3)

RM9:  independent (atlases only; one item with the roadmap's P3.5 palette canvas since
      2026-12-21; the canvas half built 2026-12-26, the atlas half not started,
      render_model.md §14)
RM10: independent (scene manager only)
RM12: independent (the window leaves the public API)
```

### RM1 — The painter

The public contract of §2, without effects. Each step is committed on its own.

*Order* (changed 2026-11-16; was painter core, then scene painters and scene canvases, then
layers): layers come before painter state. They only add to what exists — a scene without
layers draws exactly as today — they hold most of the questions still open, and they give
the texture allocator its first user. Painter state is a refactor of `painter.hh` with
nothing new to show, so it follows the scene canvases. Since R37 (2026-11-17) there is one
painter, so there are no scene painters to build.

1. **The texture allocator** (§3.3): `texture_allocator` and `texture_handle`, tested
   alone, with the `SDL_EVENT_LOW_MEMORY` and render-reset handlers; failures counted in
   `draw_failure_count()`; `texture_pool_stats()` and `trim_texture_pool()`. *Done
   2026-11-16:* `src/neutrino/video/texture/texture_allocator.*`, `texture_handle.*`,
   `texture_table.*`, `texture_spec.hh`; tests in `test/video/test_texture_allocator.cc`
   (suites `neutrino::detail::texture_allocator` and `neutrino::detail::texture_table`),
   which check the invariants after every step.
2. **Layers.** `detail::layer_stack` (§3.4), tested alone; a scene context owned by
   `base_scene`, with `declare_layer` and `style_of(id)` as protected scene members; the
   one painter, owned by the application, with its save stack and the free `push_layer` /
   `pop_layer` / `scoped_layer`, `push_state` / `pop_state` / `scoped_state`, `clear()`
   and `needs_redraw()`; the base layer, internal (R45); on-demand layers; the frame steps
   of §3.2 in the scene manager, with `abort_frame()` when `render()` throws; the default
   compositor; layer styles without effects (§2.7) and the alpha rules of §2.8; inspection
   (§2.14). *Done (2026-11-22):* all of it but inspection; tests in
   `test/video/test_layer_stack.cc`, `test/scene/test_scene_frame.cc` and
   `test/scene/test_compositor.cc`. *Exit:* scenes without layers draw exactly as today; a
   layered test scene renders as specified.
3. **Scenes' pictures.** Each scene canvas (internal, R45) from the allocator, copied
   into the window in stack order with the blend its flags give; the compositor draws onto
   it; the pooled textures of the window's old pixel size dropped on a resize; `below()`; `screenshot()` in place of
   `capture_frame()` (R46); R41: the scene canvas's texture taken when first needed, the base
   layer's texture as the scene canvas, with a test switch, and the every-frame scene canvases of
   hidden scenes given back. *Done so far (2026-11-22):* `detail::scene_canvas` (§3.1), owned by
   `base_scene` and run by `scene_frame`; a scene without layers draws onto it, and the
   scene manager copies the scene canvases into the bound target, 1:1, with the blend from the
   scene's flags; R42's mirrored geometry for scene canvases and layers; hidden scenes give back
   the textures of their every-frame scene canvases and layers. The compositor (R43):
   `composition`, `default_compositor`, `set_compositor` / `get_compositor`, `below()`,
   every flat setting of `layer_style` with `layer_scale` and `destination`. The base
   layer's texture as the scene canvas (R41), the bottom full-screen scene straight into the
   window (R44), the window's clear skipped under a covering canvas. `screenshot()` (R46).
   Tests in `test/video/test_canvas.cc`, `test/scene/test_scene_frame.cc`,
   `test/scene/test_compositor.cc` and the layer presentation case in
   `test/video/test_layer_stack.cc`. *Done (2026-11-23):* the old size's pooled textures
   dropped after the first frame at a new window pixel size (`application::on_render`;
   tests in `test/video/test_texture_allocator.cc`). Dropped from the step (R47): the
   simplex picture on an on-demand layer. Checked in a real window with KE (2026-11-23).
   *Exit:* tutorials, demos, simplex and
   the games unchanged (±1 on blended pixels in overlays).
4. **Painter state** (R48, R49). Each scene's own `painter_state` and save stack, current
   during every call the scene manager makes into it; painter calls with no scene current
   fail ENFORCE; `painter.hh` sets the SDL state each call uses from it (colour and blend;
   the line style for `draw_line`; the blend's form for textured draws); the renderer's
   own state is scratch. The default blend `blend`, for every draw, textures included;
   `alpha_mode` on textures (targets premultiplied, the others straight) with
   `set_alpha_mode()`; `blend_premultiplied` and `add_premultiplied` out of the public
   enum; `texture::set_blend_mode` removed; `to_image()` straight. Drawing into a failed
   layer or scene canvas does nothing. Simplex runs `on_create` as its scene; the test harness runs
   tests inside its scene.
   *Done before (e9f9c59):* `push_state` / `pop_state` / `scoped_state` /
   `get_painter_state` on the renderer's state, and the clip the painter's own (R39).
   *Done (2026-11-23):* R48 (0dd95af): each scene's state and saves, current during every
   call into it; ENFORCE outside scenes; per-call SDL state; simplex and the test harness.
   R49: the painter's blend for every draw, `alpha_mode`, `to_image()` straight, the default
   `blend`; tests in `test/video/test_blend_mode.cc`. Failed layers and scene canvases discard
   what is drawn into them, through a painter flag instead of the 1×1 sink R48 planned;
   the bottom scene without layers keeps drawing into the window; tests in
   `test/video/test_layer_stack.cc` and `test/scene/test_compositor.cc` (suite
   `neutrino::failed targets`). What is current — the scene, the frame, the bound target —
   moved from file statics into one `application_scoped` `detail::painter_context`,
   checked when each frame starts and ends.
   Deferred: `custom_blend` (R48). *Exit:* every existing test pixel-identical, except
   where R49 changes pixels on purpose: translucent primitives drawn with the default
   blend, and translucent pixels of target textures drawn again or read back.
5. **Custom compositors.** `set_compositor` / `get_compositor` on the scene,
   `composition`, wrapping. *Done (2026-11-22):* all of it, built with step 3 (R43);
   wrapping tested in `test/scene/test_compositor.cc` (suite `neutrino::compositor
   wrapping`: the default compositor and a game's own wrapped and put back, nested
   wrappers, a wrapper reading `below()`). Transitions over the old scene's last frame
   come with RM5.
6. **Quads.** `quad_params` with tint and crop; `draw_picture` with the fit modes; every
   placement rule of §2.13. Independent of the painter; may go first. *Done (2026-12-04):*
   `draw_picture` at a point and in a rectangle, `quad_params`, `fit` (now `fit_mode`, R53), `insets`; the
   premultiplied tint shared with `draw_texture` and `draw_texture_quad`; tests in
   `test/video/test_draw_picture.cc` (each rule read back from a target, and parity with
   the sprite path). The software renderer cannot show a diagonal swap (render_model.md
   R50), so for diagonal flips the tests check where the picture lands.

*Tests:*

- z-order is independent of call order;
- drawing with no layer pushed lands on the base layer, under every declared layer, drawn
  as it is; `style_of` refuses it;
- a layer is cleared at its first push; an on-demand layer survives a frame and is combined
  in a frame that does not push it; an every-frame layer that is not pushed shows nothing
  and gives its texture back; a layer never pushed never takes one;
- premultiplied combining leaves no dark fringe; half opacity halves colour as well as
  alpha; a `mul` layer sees only itself; a `mod` layer leaves uncovered pixels unchanged;
- the scene canvas's opacity fades the whole scene; an overlay over a full-screen scene;
  `below()` returns the scene canvases of the lower scenes;
- a custom compositor draws one layer twice, mirrored, and hides another; a wrapping
  compositor calls the one it wraps;
- the allocator alone, with its invariants (§3.3) checked after every step (done, step 1);
- `needs_redraw(id)` gives one answer for a whole frame and turns false after a frame that
  pushes the layer; an on-demand layer that needs a redraw and is not pushed shows nothing;
  an on-demand layer that takes a pooled texture never shows its previous owner's pixels; a
  layer with its own `size` keeps its contents through a resize; a scene below the top
  takes the new render size when it is next drawn;
- a `render()` that throws with layers pushed leaves the target it started with bound; a
  `texture::bind()` scope that outlives its layer fails at `pop_layer`;
- a scene popped and pushed again reuses its textures from the pool;
- with sharing on and off, a layered scene gives the same pixels; a scene that shakes its
  base layer takes a scene canvas texture and gives it back when the shake ends; a scene hidden
  under one with `hides_below` gives its every-frame scene canvas's texture back, and an
  on-demand scene canvas keeps it;
- the clip rect clips; a draw colour set in one scene does not leak into the next, from
  its `render()`, its update or an event handler; a scene's colour lasts from its
  `on_enter` to its frames; a draw or a state function with no scene current fails; a
  push left at the end of an update fails, after it is undone; a colour set on the
  renderer through `native()` does not reach a neutrino draw;
- sprites drawn with `add` add; a `compose()`d texture with translucent edges keeps them
  when drawn again; `to_image()` of a premultiplied texture is straight; drawing into a
  layer whose texture failed changes nothing;
- each ENFORCE of §2.15;
- pixel tests for tint, crop and each fit mode.

*Exit:* everything that draws today draws unchanged on its scene canvas; a layered test scene
renders as specified.

*Exit checked (2026-12-05).* In a real window, each program was captured at the same moment
of its run in the tree before RM1 (245dd12, built with the lib_sdlpp of its day, 29b0246)
and now, and the two compared pixel by pixel:

- unchanged: tutorial 01, `neutrino_sprite_demo`, `neutrino_map_viewer`, Luxor (no picture
  yet: a blue screen in both);
- changed only where something moves: KE (bricks and frame identical), drawing tutorial 05,
  the demoscene, the simplex starfield;
- changed on purpose (R49): translucent primitives blend as their alpha says, where the old
  tree drew them opaque — the HUD panels of tutorial 03 and drawing tutorials 02–04, the
  panel and circle of drawing tutorial 01, the demoscene's HUD. Tutorial 03's panel, black
  at 160/255 over the sky, lands within 1 of the blend formula;
- broken before, working now: tutorial 02 (black in 245dd12).

The layered test scene is drawing tutorial 12, `tutorials/drawing/12_night_lake.cc`, whose parts
drawing tutorials 06–11 show one at a time: on-demand scenery that
its compositor scrolls at three speeds and wraps, a 320×180 world layer under a
full-resolution on-demand HUD, an `add` layer of trails faded instead of cleared, a `mod`
grade faded in through its opacity, a `mul` vignette, a reflection drawn in flipped strips, a
heat haze in shifted strips, a hit's shake and flash that leave the HUD still, TV-off and spin
transitions in which every part scales and turns about one pivot, and a pause overlay
(`pauses_below`) that shows the frozen scene on a card through `below()`. Each state was
checked in a real window, in the debug and the shared builds. Found on the way: a layer kept
between frames and faded by a small alpha each frame never reaches black — 8-bit rounding
keeps the last `0.5 / alpha` levels, a faint haze where the trails were — so the tutorials
fade in steps of alpha ≈ 0.26, which leave at most 1/255.

### RM10 — The pinned scene

`pin_scene` / `unpin_scene` and the slot in `scenes_manager`; pausing by change of state
(of the stack and the slot; flags are fixed, R55); `passes_input`; resize notices to the
pinned scene (§2.11).

*Done (2026-11-14):* `pin_scene` / `unpin_scene` (`scene_stack.hh`), the slot,
`passes_input`, resize notices, rollback of a failed pin, `finish()` clearing the slot.
The pinned scene is the last element of `m_stack`, marked by `bool m_pinned`, so
rendering, updating and the input chain need no change; `active_count()` and
`active_top()` give the part of the stack push, pop and replace act on. Tests:
`test/scene/test_scenes_manager.cc`, suites `passes_input` and `pinned scene`.

*Done (2026-12-08):*

- Fixed flags (R55): the scene manager reads `flags()` when a scene enters the stack and
  fails ENFORCE when it later changes, `passes_input` included; the console is pinned while
  open and toggled by a `global_action`.
- Pausing by change of state (R29): after every push, pop, replace, pin and unpin; each
  scene records whether it was told `on_pause`. `replace_scene` now pauses and resumes too.
- The safety net (R56, closes O14): `scenes_manager::drop_faulted_scene()`; replaced the
  same day by R57: a scene that throws ends the application, and nothing is dropped or
  rolled back (the rollback of a failed `on_enter` went too). Review fixes with it: one
  routine for every change of the stack (`change_stack()`), which reads the flags first,
  tells the scenes only while neither the leaving nor the entering scene is on the stack,
  and sends nothing to the scenes below a pinned scene replaced by another.
- Tests (`test_scenes_manager.cc`): the busy spinner and the game both paused; the order of
  the notifications around `on_enter` / `on_exit`; replace; a throwing `on_pause`; the
  pairs balanced under a pausing pinned scene; R57 (suite `a scene that throws ends the
  application`: a throw in `fixed_update`, `render` and `handle_event` leaves the frame or
  the event, and shutdown exits the scene; a throwing `on_enter` and `on_pause`; a throwing
  `global_action` in `test_action_table.cc`); the flags read first; a `screenshot()` in
  `on_pause`; a pinned scene replaced in place.

- The exit demo: KE's console (`games/ke/scenes/console_scene.{hh,cc}`), toggled on `` ` ``
  by a `global_action` the application owns; the scene, pinned while the console is open,
  slides a translucent panel with the level, score and lives down over the frozen game,
  and unpins itself once it has slid back up. No typing. Test: `ke_tests`
  (`games/ke/tests/test_console.cc`) — the game's clock stops while the console is open and
  runs again once it has gone; skipped without KE's archive.

*Exit:* a console-style scene pinned over KE while open, toggled on `~` by a
`global_action`, that slides down, takes the keyboard and freezes the game. Text input, a log backend and a command registry are
follow-ups outside RM10. *Met 2026-12-08: RM10 is done.*

### RM2 — Sprites and the camera

Sprites redone on atlases and the painter, the camera as painter state, and the old sprite
layer deleted. *Designed 2026-12-17* with the user (§2.20, render_model.md R62,
[`sprite_layer_plan.md`](archive/sprite_layer_plan.md) S1–S19). It was "World and sprites on the
painter"; the user split the maps off into RM11, to be taken up in their turn. Of the
questions RM2 held:
- where the camera is applied (O4) is answered: painter state, the position's type deciding;
- float world positions are `world_pos`;
- y-sorting map objects with actors is the game's own sort (S16);
- text on a zoomed camera waits for text's `world_pos` form;
- map layer opacity and tint, and the world's layer classes, went to RM11.

No backward compatibility (S19): each step ports its users and deletes, in the same commit,
what it leaves without users (sprite_layer_plan.md §3). Steps, each green and committed on
its own, each with an independent review:

1. *The atlas owner* (S1–S5). *Done 2026-12-17.*
   - `atlas::create`, `load_picture` returning an `atlas`, and pivots on images through
     `image_bank_builder::add` into the atlas;
   - `draw_picture` holding an image by its pivot when `quad_params::pivot` is unset;
   - `get_picture_properties`, `slice_image` and `slice_grid`.

   It deletes the public `register_atlas`, `unregister_atlas` and `picture_size`, and ports
   drawing tutorials 14 and 15, KE's sprite gallery and `examples/render`. Tests:
   - the owner's lifetime and moves;
   - an address into a released atlas fails;
   - the refused temporaries;
   - pivots carried and drawn, and the override;
   - the properties;
   - slicing;
   - a device reset.
2. *Sprites* (S6–S9). *Done 2026-12-18:* `video/sprite/sprite.hh` (the internal
   `sprite_registry` held by the application, as the fonts are), the new `draw_sprite` forms
   in `video/sprite/draw_sprite.hh` beside the old ones until step 6, `sim_duration` moved to
   `<neutrino/durations.hh>`; tests in `test/video/test_sprite.cc`.
   - `sprite`, `sprite_id`, `sprite_frame`, `sprite_loop`;
   - the `create` overloads and `sprite_builder`;
   - the three queries;
   - `draw_sprite` at a frame index.

   Tests:
   - the owner and its id;
   - each way to make one, and their checks;
   - the queries, and `sprite_frame_at` at every boundary;
   - images from two atlases;
   - a sprite whose atlas is gone fails at the draw;
   - drawn equal to `draw_picture` of the frame's image.
3. *Instances* (S10–S14). *Done 2026-12-18:* `video/sprite/sprite_instance.hh`; tests in
   `test/video/test_sprite_instance.cc`.
   - `sprite_instance`, `advance` and `sprite_event`;
   - `draw_sprite` of an instance.

   The old `sprite_instance` held the name, so this step ports its users (`sprite_demo`,
   platformer tutorials 02 and 03) and deletes the old `sprite_instance` and
   `sprite_set_handle::spawn`. (The demoscene's `sprite_state` is a struct of its own, not
   the old layer's.) Tests:
   - leftover time carried over many ticks;
   - several frames in one advance;
   - `loop` against `once`, where a loop never finishes;
   - the flags;
   - a start past the length;
   - switching by assignment;
   - copies;
   - a dead sprite id fails.
4. *KE and Luxor.* *Done 2026-12-18*, with four choices the user made that day (R62):
   - each KE sheet is an atlas and a sprite of all its pictures, the enemies' held by their
     BOB offsets; a frame KE picks from state is that sprite drawn at a frame index; the
     sparks and the capsules are sprites the game plays as instances, in its tick
     (`games/ke/assets/sprites.hh`);
   - the play scene keeps its backdrop and sprite layers, draws its bands in order, and sorts
     every band by y, stably, as `sprite_batch` did, so overlapping sprites stack as before;
   - Luxor's loader cuts a classic `.spr` sheet into pictures on the CPU (an `image_bank`),
     since a `.spr` file holds no timing and Luxor draws no sprites yet;
   - KE's sprite gallery moves too, so KE uses nothing of the old layer.

   It deletes `sprite_cache`, `sprite_set_handle`, `acquire_sprite`, the cache's
   `service_locator` slot and `key_for(const sprite_def&)`, with their tests. The cache's
   other users move with it: three tests build a `sprite_set` instead, and drawing tutorials
   02 and 03 hold one until step 5 ports them. At the user's word it also deletes
   `resource_lease` and `resource_cache_core::retain`, which nothing used once the cache
   went; the tile cache keeps its plain handles. Every frame of every KE sheet, drawn both
   ways, is the same, and so is the game played at a fixed tick, where no spark or capsule
   is mid-animation. Tests (`games/ke/tests/test_sheets.cc`): KE's sheets against the BOB
   data; the sparks' and capsules' pictures and timing; a spark going on the tick it has
   played. Luxor's: cells wider than tall, and a GVF file refused.
5. *The camera* (S18). *Done 2026-12-19*, with five choices the user made that day (R62):
   - a draw at a `world_pos` with no camera set fails (O16);
   - the old camera header's map math (`to_screen`, `visible_cell_bounds`,
     `visible_cell_range`, `cell_to_world`) becomes internal to the world renderer, until
     RM11 turns `visible_world_bounds` into cells;
   - `visible_world_bounds`, returning a `world_bounds`, instead of the sketched
     `visible_world_rect`; `world_rect`, left unused, goes;
   - drawing tutorial 02 becomes `02_drawing_order` ("Drawing Order");
   - tutorial 03 draws its parallax planes with the sheet's backdrop pictures.

   Done: `video/painter/camera.hh` (`camera`, `with_parallax`, `visible_world_bounds`),
   `set_camera` and the camera in `painter_state`, and the `world_pos` forms of
   `draw_picture` and `draw_sprite`. Tutorial 02 orders by declared layers, call order and
   a `std::stable_sort` by y; tutorial 03 draws its planes through `with_parallax` cameras
   and only the tiles `visible_world_bounds` shows; the map viewer's camera target is a
   `world_pos`. It deletes `video/world/camera.hh`, `sprite_batch` (with its `draw_layer`
   band and `sprite_draw`), `world_compositor`, `render_layer`, `layer_view`,
   `texture_layer` and `world_rect`, with their tests, and what they left without users:
   `world_renderer::parallax_rest()` and its `draw` with an after-layer callback. The
   website waits for its own rewrite. Tests (`test/video/test_camera.cc`):
   - a `world_pos` draw equals a `render_pos` draw at the projected point, unrounded;
   - the zoom scales the distance and the picture, times the draw's own scale;
   - parallax, in numbers and drawn;
   - the screen is the target drawn, under a logical presentation too;
   - `pop_state` restores the camera, and each scene keeps its own;
   - `visible_world_bounds`;
   - no camera, and a camera refused.

   The map math's tests moved with it (`test/video/world/test_map_cells.cc`).
6. *What the world does not use of the old sprite layer.* Decided with the user 2026-12-19:
   everything about the world goes to RM11, which will refactor it, and until then the world
   code only has to compile. So the world renderer's port (S17) moves to RM11, with the
   rest of the old layer it draws with. *Done 2026-12-19:* it deletes `sprite_def`,
   `sprite_def_builder`, `sprite_set` and the Aseprite loader (`atlas_loader`), which nothing
   uses, with their tests. Luxor's `.spr` parser keeps its cells in a `sprite_grid` of its
   own (`cell_w`, `cell_h`), the user's choice over holding the slicer's `grid_params` or
   keeping `sprite_def`. Considered, and not taken: porting the world renderer now, with its
   tile cache deleted or ported to atlases, and the tiles' time passed to `draw` or advanced
   by the game.
7. *`get_renderer()` internal.* Moved to RM12 by the user on 2026-12-19, with
   `get_window()`, which goes too.

Each step brings its website pages along. *Exit:*
- KE's frames identical except ±1 on blended pixels;
- no doc describes the deleted parts of the old layer. What is left of it moved into
  `video/world/` (2026-12-19), so `video/sprite/` holds only the new layer; its deletion
  moved to RM11 with the world, and nothing outside `src/` calling SDL_Renderer to RM12
  (narrowed to the window on 2026-12-20: `get_renderer()` stays public, R1).

*Done 2026-12-19*, with step 6.

### RM3 — Geometry and primitives

Public `draw_geometry` (textured triangles, per-vertex colour); thick and gradient lines,
curves. *Designed 2026-12-08* (§2.17, render_model.md R58). Steps, each green and committed
on its own:

1. *Triangles* — `vertex`, `uv_pos`, `uv_wrap`, `draw_geometry` with its three sources and
   its checks. Tests: each source, a premultiplied source, snapping, a picture's uv bounds,
   a repeat the renderer cannot do counted. *Done (2026-12-08):* all of it; tests in
   `test/video/test_draw_geometry.cc`, read back from a target (parity with
   `draw_rect_fill` and `draw_picture`). The software renderer the tests run on wraps any
   size, so the counted repeat is tested through its rule. lib_sdlpp gained
   `can_wrap_npot_textures()` and geometry without indices for it.
2. *Lines* — `line_params` with `draw_line`, `draw_polyline` and `draw_rect`; the width and
   length gradients, ends, corners, the `line_style` patterns; `draw_line_thick` through them. Pixel tests:
   a width-1 line against `draw_line`, a width-5 beam against five lines, the cursor against
   three rectangles, each end and corner, `cut_angle`, dashes across a corner. *Done
   (2026-12-09):* all of it; the triangles are built in `line_mesh.cc`, apart from the
   renderer. Tests in `test/video/test_draw_lines.cc`, in two kinds. Read back from a target
   where every vertex is whole, since the software renderer cuts vertices to whole pixels:
   rows and columns against `draw_line`, crisp widths, flat and extended ends, the length
   gradient, dashes across a corner, square dots, a translucent polyline blended once in
   every corner style, the painter's blend kept through corners and dashes, points closer
   than a thousandth of a pixel as one, a U-turn's turn pixel, `draw_line_thick`,
   snapping, the checks. On the triangles themselves, drawn by a reference rasteriser that
   samples pixel centres and owns shared edges by the top-left rule, as GPUs do: the
   cursor against three rectangles, round ends and their two colours, each corner,
   `cut_angle`, the width gradient's sides, round dots, round shapes at width 0.5, no two
   triangles in a row sharing two corners, an end segment lending its corner all its
   length, and no pixel covered twice for every corner, end and width, open and closed,
   with both gradients. An independent review's findings are fixed and each has its test;
   every test was checked to fail with its fix undone.
3. *Curves and fills* — the five curve functions, tested against the exact curves for the
   tolerance; `fill_polygon` (the convex fan, ear clipping, the crossing check). *Done
   (2026-12-09):* `draw_curves.hh` and `fill_polygon`; the maths is euler's new geometry
   module (`euler/geometry`), reviewed independently, its tests checked to fail with each fix
   undone: the tolerance both ways against the exact curves, random grid polygons tiled
   exactly with no T-junctions. Tests here in `test/video/test_draw_curves.cc` (conventions
   and checks, no scene) and `test/video/test_draw_lines.cc` (a rectangle's corners against
   `draw_rect_fill`, concave shapes, a translucent fill blended once, the painter's blend
   kept, thin shapes under `pixel_snap::logical`, the checks).
4. *Exit* — drawing tutorial 13 and its page: a brix-style board with pulsing beams
   (horizontal, vertical, diagonal), each one `draw_line` with an alpha `width_gradient`; the 3-px
   cursor as one `draw_rect`; a Bézier and a filled polygon. The page opens with the theory
   (triangles and the fill rule, strips, ends and corners, flattening), its mechanics and the
   engine side. Checked in a real window. *Done (2026-12-09), checked in a real window:*
   `tutorials/drawing/13_lines_curves_and_fills.cc` and its page
   (`website/docs/tutorial/drawing/13-lines-curves-and-fills.md`, five diagrams computed from
   the geometry), and the reference on the Drawing concept page (§2: wide lines, curves,
   fills, triangles). Each laser is brix's five alphas, each given twice so it holds over its
   pixel; key B draws brix's way (five lines, three rectangles) beside it, T every curve at
   6 px, P the Bézier's points. Checked headless, the frames read back: through OpenGL and
   OpenGL ES (SDL's offscreen driver) the lasers and the cursor are brix's pixel for pixel at
   five points of the pulse; through the software renderer they blend at the band edges,
   which it cuts to whole pixels, as the page says. 3000 steps of random drags, both
   tolerances and both ways threw nothing.

*Exit:* a brix-style beam (one `draw_line` with an alpha `width_gradient` instead of five
lines, diagonal too) and cursor (one `draw_rect` with `line_params` instead of three) demo:
drawing tutorial 13. *Met 2026-12-09: RM3 is done.*

### RM4 — Meshes and effects

`mesh` and the `mesh_effect`s ported from lib_sdlpp with the changes of §4.2; `draw_mesh` on
atlas pictures, layer textures and scene canvases. *Designed 2026-12-15* (§2.18, render_model.md
R60). Steps, each green and committed on its own:

1. *Core* — `mesh_grid`, `mesh_params`, `draw_mesh` for pictures and textures,
   `per_corner`. Tests: with no effects a mesh is `draw_picture` / `draw_texture` pixel for
   pixel; the grid's corners, points and colours as laid; the `source` part; a picture's
   clamp, a texture's clamp and repeat; two effects in both orders differ; every ENFORCE.
   *Done (2026-12-15):* `draw_mesh.hh`, `draw_mesh.cc` and the picture's clamp
   (`mesh_clamp.hh`, private). Tests in `test/video/test_draw_mesh.cc`, read back from a
   target: no effects against `draw_picture` / `draw_texture` on pages and textures whose
   width is not a power of two, a part included, the tint put back; the grid as an effect
   finds it, the far corners exact; `place`, `at`, `bounds`; effects in order, of any kind;
   `per_corner`; the clamp per pixel along all four edges, against the squeeze of clamping
   corners; a texture's wrap; cells at fractional places meeting, no tint left; every
   ENFORCE and what draws nothing. On the clamp itself: 300 random grids whose pieces pair
   every inner edge bit for bit, and points near the largest floats cut into finite pieces.
   Two independent reviews; their findings are fixed and each has its test, every test
   checked to fail with its fix undone. The canonical crossing has a directed test: an edge
   whose crossing, worked out from its two ends, differs in its last bit.
2. *The effects* — the seven of §2.18 with `advance` and `rotate_3d`'s `shade`. Tests: each
   effect's corners against the formula, and a pixel test of each read back from a target.
   The seam test finds the grid at which a turned picture shows no bend along a cell's
   diagonal; the default grid is set from it.
   *Done (2026-12-15):* `mesh_effects.hh`, `mesh_effects.cc`. Tests in
   `test/video/test_mesh_effects.cc`: each effect's corners against its formula, on the grid
   as laid and after an effect that moved part of it (anchors, middles and distances on the
   current box, the waves on the grid); a pixel test of each of the seven; rotate_3d's
   order, pivot, larger side, its clamp at 100 times and its shade, clamped; advance()
   wrapping, a vast step and one just below 0; effects as values; every refusal, by its
   message; values far from 1 drawn finite. The seam test set the default grid to 9 × 9 (the
   user chose the measure: any turn, in render pixels): 0.45 pixels, 8 × 8 0.57. One
   independent review; its findings are fixed, each test checked to fail with its code
   broken.
3. *Exit* — drawing tutorial 15, "Meshes and effects", in the launcher, and its page: a
   waving flag, a card flip with shading, a lens made with `per_corner`, heat haze over part
   of a layer in a compositor, a brix-style board made with `compose()` and turned with
   `rotate_3d`. Checked in a real window.
   *Done (2026-12-15):* `tutorials/drawing/15_meshes_and_effects.cc`, the page
   `website/docs/tutorial/drawing/15-meshes-and-effects.md` and a Meshes section on the
   Drawing concept page. The board also goes through the skews, `perspective`, `pinch_punch`
   and `wave_vertical`; G draws every mesh's grid with one more effect. The launcher's 13
   cards scroll, and a card the keys move to is scrolled into view; its tests click a card
   below the first screen. One independent review; its findings are fixed, the launcher's
   tests checked to fail with the scrolling or the arrows broken. Checked in a real window
   (2026-12-15).

*Exit:* every effect has a pixel test; a subdivided `rotate_3d` shows no seam; drawing
tutorial 15.

### RM5 — Layer effects and transitions

Composite `effects` applied when combining; effects on part of a layer; transitions over
the old picture. There are no explicit painters (R37): rendering into a texture is
`compose()` (§2.12). *Designed 2026-12-15* (§2.19, render_model.md R61). Steps, each green
and committed on its own:

1. *Layer effects* — `layer_style::effects` and `grid`, combined through a mesh after the
   flat style; `draw_layer(id, settings)` with them. Tests: with no effects a layer is
   combined pixel for pixel as before; with effects it is `draw_mesh` of its texture onto
   the rectangle the flat style gives, for each flat field, a `source`, a `destination` and
   a layer with its own size; the grid's rule, and a grid set; the effects in order after
   the flat style; `tint × opacity` and the blend; the checks.
   *Done (2026-12-15):* `layer_style::effects` and `grid`, drawn by `draw_composited`
   (`composite_draw.cc`) with the grid and effects code `draw_mesh` uses (`mesh_lay.hh`).
   The user decided two things R61 left open: the mouse is mapped through the flat style
   only, and a layer's `source` must have area and lie inside the layer, with effects or
   without. Tests in `test/scene/test_layer_effects.cc`: the grid's first corners for each
   flat field, a source part, a destination, a layer with its own size and letterbox bars;
   the grid's rule from 9 to 256 cells, in render units, the same as the layer turns or
   moves, and a grid set; the same pixels as `draw_mesh` of the layer's texture; an effect
   that changes nothing on a grid of whole cells, the same pixels as the quad, and over a
   layer below with each blend at full and half opacity; the effects after the flat style
   and in order; the texture clamped; `draw_layer` with effects; effects through
   `std::ref`; a scale of 0; the mouse through the flat style; every check, by its message.
   One independent review; its findings are fixed, and every test was checked to fail with
   its code broken. The blend test found that SDL 3.4.0's software renderer draws
   premultiplied textured triangles as a plain copy, so meshes of layer textures replaced
   what was below them. neutrino-cmake now pins SDL 3.4.22, the first release with the fix
   (`55c3dac`). Under 3.4.22 a KE test failed now and then: sdlpp's `game_application` kept
   its window past `SDL_Quit()`, and a second start of the same application destroyed its
   new window through the old one's address. It now releases them just before SDL quits
   (lib_sdlpp `6553986`). The tests also pass on OpenGL. A second review found that a
   layer that mirrors the scene canvas holds only the part of the render area its target shows:
   under an overscan, or an integer scale on a smaller target, the render area reaches
   past it. The grid over such a layer drawn whole, its picture stretched onto a
   destination and the `source` check now keep to the part the texture holds.
2. *Transitions* — `transition`, `transition_frame`, the three stack calls with one; the old
   picture, the pinned scene excepted; the held new scene (`on_pause` / `on_resume`, no
   updates, no input, its UIs); updates on fixed steps, stopped by a pausing pinned scene;
   drawing over the new scene, into the window too (R44); the end; a change while one runs;
   a change that leaves no scene; a transition that throws. Tests with a transition that
   records its calls.
   *Done (2026-12-16):* `transition` and `transition_frame` (`scene/transition.hh`), the
   three stack calls with one (`scene_stack.hh`), run by the scene manager
   (`running_transition.hh`, `scenes_manager.cc`) and drawn at the end of the new scene's
   frame (`scene_frame.cc`). The old picture is drawn again into a pooled texture of the
   window's size, on the same pixels; the pixels whose centres are in its render area are
   then copied 1:1 over black onto a second pooled texture, opaque, with no modulation of
   its own, and the first goes back at once. While a transition runs, the base
   layer's texture never serves as its scene canvas (R41): the transition would draw on
   the base layer. The user decided three things the design left open: `draw_old`'s parts
   (no area: nothing; not inside the picture: refused, judged in its pixels), an old picture
   that cannot be made (the change without the transition) and a transition that holds none
   (refused at the call). Tests in `test/scene/test_transitions.cc` and one in
   `test/ui/test_ui.cc`: the value and its refusal; each stack call; `pixels()`' rounding and
   `draw_old` moved, tinted, empty, outside and not finite; the old picture without the
   pinned scene, of the render area under a letterbox, black where a scene left it
   transparent; the held scene's `on_pause` / `on_resume`, no update, no events, no input,
   its UI's clicks, the scenes below an overlay updated without input; a scene a pop uncovers
   kept or made paused; the steps before the scenes', stopped by a pausing pinned scene;
   drawing into the window, onto a scene canvas, with layers and a compositor, under an overlay,
   below the pinned scene, with the default painter state, a push left; the end and the
   picture back in the pool; a change while one runs, with a transition, without one, and
   pinning; a change that leaves no scene; a picture that cannot be made; a throw in each
   call; `finish()`. Every test was checked to fail with its code broken.
   *Reviewed (2026-12-16):* an independent review found the old picture a pixel off where
   the render area starts inside a pixel (an overscan, an integer scale larger than the
   window): copied and drawn back through SDL's presentation, it moved by a pixel on the
   software renderer and left a black edge on OpenGL. It is now kept on the window's pixel
   grid and drawn in whole pixels (the user's choice). A device reset that could not make the
   picture again ended the application; a reset that loses it now ends the transition at
   the next step (the user's choice). A part far outside wrapped in `int` and drew nothing
   instead of being refused; it is judged in double. A pooled texture kept its last owner's
   colour and alpha modulation, so `draw_old` with a white tint could draw a faded picture;
   the picture now has none of its own. Of several changes in one event pump, a later one's
   picture is the stack the earlier ones left: kept and documented (the user's choice).
   Tests: the whole picture drawn back under ten presentations, on the software renderer
   and OpenGL; a part moved by a fraction across and down, one stretched, one clipped; a
   texture's leftover modulation; each reset; a part far outside; two changes in one pump.
   Each was checked to fail with its fix undone.
3. *The built-ins* — `melt`, `crossfade`, `fade_through`, `wipe`, `slide`. Tests: each one's
   picture at set times, read back with `screenshot()`; the melt repeatable by its seed,
   each column's delay within one step of its neighbour's; every refusal.
   *Done (2026-12-16):* `melt`, `crossfade`, `fade_through`, `wipe`, `slide` and
   `transition_direction` (`scene/builtin_transitions.hh`, in `neutrino.hh` too), each a struct of
   fields that becomes a transition when given (`builtin_transitions.cc`); the melt's delays
   and fall in `transition_math.hh`, and `fade_through`'s colour filled by
   `fill_whole_pixels` (`running_transition.cc`), on the pixels `draw_old` draws. The user decided seven things
   the design left open: the shape (fields and a conversion), a melt that moves between ticks,
   a speed of 0 refused, a seed of 0 when not given, a `fade_through` colour that must be
   opaque, a frame before the first update of a duration of 0 showing the end, and `left`
   when no direction is given. Tests in `test/scene/test_builtin_transitions.cc`: the fields,
   their defaults and every refusal, a refused one queueing nothing; the crossfade and the
   fade through black and through a colour at each quarter; the fade's colour on the old
   picture's pixels on a render area that starts inside a pixel; the wipe and the slide in
   each direction, a quarter in, and on a render area that starts inside a pixel; a duration
   of 0; the step each ends at; the melt's delays for 64 seeds and their values for one,
   its fall, its picture at set times at two speeds, the same and another seed, the step it
   ends at at three speeds, and columns that meet, with edges on pixel centres and more
   columns than pixels; a built-in drawn through a game's own transition, with a clip. The
   fade's colour is checked under the ten presentations step 2's picture is. The time is
   summed in double: at the default step of 1/120 s, summed in float, a 0.5 s transition
   would end a step late. The tests pass on OpenGL. Every test was checked to fail with its
   code broken, except for two breaks that change nothing at these sizes: a melt column's
   width computed on its own rather than as the difference of shared edges (it opens a gap
   only on targets thousands of pixels wide), and the colour filled through SDL's
   presentation rather than in whole pixels (on the software renderer and OpenGL it lands
   on the same pixels at all ten presentations). Both are kept, the same by construction on
   any renderer.
   *Reviewed (2026-12-16):* an independent review found five defects, each reproduced.
   A part's far edge an ulp past a render-area edge on a pixel centre was refused: the
   wipe right or down and the slide left or up threw on a render area at x 24.5, and the
   melt threw after the render size changed (in 90 of 181 sizes). The slide and the melt
   drew into a letterbox's bars, and the slide's part still inside left a sliver of the old
   picture or the new scene where it met the uncovered edge. After the render size grew, the
   melt's columns narrower than a pixel of the old picture drew nothing, a seam. And at a
   step of 1/100 s or 1/50 s a timed one ended a step late. Fixed: an edge less than half a
   pixel outside is taken on the area's edge, and `draw_old` and the fill keep to the render
   area's pixels. The user decided the rest: the slide moves the whole old picture and the
   melt each whole column, what leaves the area not drawn; a part drawn at another size
   takes the old pixels under its pixels' centres; and a timed one ends at the step nearest
   its duration. The time is still summed in double: with the nearest step a 0.5 s one no
   longer needs it, but summed in float a 60 s one ends a step early at 1/120 s and a
   120 s one a step late. The roadmap had claimed the wipe and the slide were tested in
   each direction on a render area that starts inside a pixel; only the left ones were.
   Tests added: every step of the wipe and the slide in each direction, and of the melt
   with edges on pixel centres and not, checked pixel by pixel against the rules under no
   presentation, the ten, and two at 1.25 pixels a unit; the render size changing under
   each built-in, the melt's bottom row without a seam; `draw_old` keeping to the render
   area, at its own size, stretched and under a clip that reaches into the bars, an edge an
   ulp past it on a pixel centre, and parts narrower than a pixel stretched; the end at the
   step nearest the duration at five steps, between two steps, and at 60 s and 120 s; a
   melt whose columns have fallen an exact half pixel. Every fix was checked to fail its
   tests when undone, in 24 ways. A melt drawing each column's top part rather than the
   whole column is caught only where a column has fallen an exact half pixel, leaving the
   bottom row to the new scene: SDL floors a presented size and centres it, so a render
   area's edges lie on whole or half pixels, where elsewhere the top part, moved, comes to
   the area's edge or past it. The tests pass on OpenGL.
4. *Exit* — drawing tutorial 16, "Layer effects and transitions", in the launcher, and its
   page: brix's board as a layer turned with `rotate_3d` in its style; the world's layers
   wobbled by one wave each under a still HUD (O3); two scenes switched by keys through each
   built-in, the melt among them. Checked in a real window.
   *Designed (2026-12-16), decided with the user:* two scenes, each switching to the other:
   the night lake (`common/night_lake.hh`), its world layers wobbled under a still HUD, and
   brix's board as a layer turned with `rotate_3d`. A key per built-in makes the switch: M
   melt, C crossfade, F fade_through, W wipe, S slide, the arrows setting the direction of
   the wipe and the slide. Each melt is given a new seed, a counter shown on the HUD, as a
   game passes its own. Tutorial 15's board drawing moves to `tutorials/drawing/common`,
   shared by 15 and 16.
   *Done (2026-12-16):* `tutorials/drawing/16_layer_effects_and_transitions.cc`, the launcher's
   fourteenth card, and its page (`website/docs/tutorial/drawing/16-layer-effects-and-transitions.md`),
   with a section on layer effects on the Drawing concept page and one on transitions on the
   Scenes page. The board drawing is `tutorials/drawing/common/brix_board.hh`; drawn through
   it, tutorial 15's board is the same, pixel for pixel. The launcher tests open part 16 and
   reach the last card from the row above the shorter last row; the latter fails with the
   clamp undone. Its frames were checked on the software renderer and OpenGL, at the
   window's size and at 560 × 300 and 600 × 400, where the render area reaches past the
   window. An independent review found no defect in the tutorial; it found doc errors, fixed
   (tutorial 15's page still drew `draw_board`; the melt's delays step by -1, 0 or +1; a
   scene a pop uncovers stays paused, it gets no second `on_pause`), and two engine defects
   the tutorial shows on a small window, each fixed as the user decided:
   - *A layer that mirrors the scene canvas was gridded over the part the window holds* (step 1's
     rule): under an overscan or a too-small window its wave's rows fell elsewhere than a
     layer of its own size's, and the boat moved against its water. It is now laid over the
     render area, and the cells laid past what it holds are cut off by where they were
     laid, before the effects, and dropped (`keep_laid_within`, with `draw_mesh`'s cutting,
     which now carries the point a corner is cut by): a point an effect moves past the edge
     is still clamped. Tests: the grid's corners under an overscan and a smaller target; one
     wave giving a mirrored layer and one of its own size the same corners under no
     presentation, letterbox bars, an overscan and an integer scale on a target smaller
     both ways and one way; the cells laid past what is held not drawn; a point moved past
     the edge showing the edge both ways. Each of 8 breaks fails them.
   - *A transition's old picture was black where the window had not shown the render
     area*, and a slide or a melt moved it into view: a black band, black chunks. The
     picture now records the pixels the window showed (`old_picture::shown`), and
     `draw_old` draws only the target's pixels that take one of them, at its own size and
     stretched (by the centre rule, found by halving). Tests: `draw_old` moved and stretched
     under an overscan; the wipe, slide and melt rules under every presentation now expect
     the new scene there. Each of 6 breaks fails them.
   The headers were renamed, as the user decided: the built-ins' `scene/transitions.hh` to
   `scene/builtin_transitions.hh` (its source `builtin_transitions.cc`), the stack calls'
   `scene/scene_transitions.hh` to `scene/scene_stack.hh`, and the internal
   `scene/builtin_transitions.hh` to `scene/transition_math.hh`; `scene/transition.hh`
   keeps the type. The engine tests pass on the software renderer (1416 cases), in the
   debug, release, shared-library and no-UI builds; the layer-effect, mesh and transition
   tests pass on OpenGL. Checked in a real window (2026-12-17), with the launcher after the
   tutorials' restructure.

*Exit:* brix-style board rotation with no readback; a Doom-style melt between two scenes;
drawing tutorial 16. *Done 2026-12-17.*

### RM6 — Atlas lifetime and device reset

Built before RM6, with the allocator (RM1, `818072a`): the two reset events call
`on_targets_reset()` / `on_device_reset()`, so on-demand layers and on-demand scene canvases need a
redraw. RM6 adds the rest of §3.9 (decided with the user 2026-12-07, R54): the texture loss
policy; atlas producers, and CPU pages under `cpu_images`; texture producers and restorers
(`from_image`, `on_lost`), every texture recreated in place; producers in `load_picture` and
fonts (not in sprites or tilesets, which are being refactored); the simplex canvas cleared;
a lost texture or a lost device ends the application. KE draws its backdrop on an on-demand
layer instead of a baked texture, and runs with `cpu_images` for its sprites.
`register_atlas` stays public for now. *Exit:* a forced device reset re-renders a KE frame
pixel-identically.

*Done (2026-12-07):* all of it.

- `66fbfd8`: the live-texture list (`texture_record.hh`: how each texture was made, its
  factory's `std::source_location`, its producer, restorer or CPU copy), `texture::on_lost`,
  `application_config::texture_loss`, the reset handler in `application.cc` (atlases, then
  every other texture; one exception naming every lost texture), atlas producers in the
  registry (same page count, page sizes and placements, else lost), the simplex canvas
  cleared. lib_sdlpp `d2b1ef6` added `texture::get_format()` for it.
- `670d3a5`: `load_picture` reads its file again or keeps a copy of its bytes; a font's
  atlas comes back from the RGBA copies of its pages it keeps for `render_text` (an indexed
  page is kept as it was).
- `253bdbc`, `4c65fd9`: KE's application in `krypton_egg.hh/.cc` and the game in a library;
  the backdrop on an on-demand 320x200 layer under an every-frame layer for the sprites (a
  frame is byte-identical to the baked texture's); `cpu_images`.
- Tests: `test/video/test_texture_loss.cc` (22 cases), the simplex canvas in
  `test/simplex/test_entry_point.cc`; the exit test is `games/ke/tests/test_device_reset.cc`
  (`ke_tests`, `52a7d52`), skipped without KE's archive.
- Review fixes (2026-12-08): every texture made from an image rests untinted (SDL copied a
  surface's colour and alpha modulation onto it, so text came back tinted by the last
  `render_text`); producers and restorers run from a copy, and their texture or atlas is
  looked up again after them (one may move or drop its own, or change the registry); an
  adopted fixed texture is named as such when lost; `from_image` returns nullopt when the
  `cpu_images` copy cannot be made. Tests: 26 cases now.

*Not covered:* tutorial 04's two baked target textures have no restorers, the render example's
atlas no producer; a reset ends them (none comes on Linux with OpenGL).

### RM7 — Text

Planned in [`font_plan.md`](font_plan.md). `draw_text` is a painter draw call: it lands on
the current layer, with no change to the call. *Status 2026-12-21:* built through FM5
(font_plan.md §6: FM0–FM3 and FM4 step 1 built, FM5 closed); a device reset rebuilds glyph
atlases since RM6 (`670d3a5`). The rest waits for a game that needs it: replacement in place
(FM6 item 1), the growing atlas (FM4 step 2), kerning and the other Phase D items.

### RM8 — Nuklear

A Nuklear backend drawing `nk_convert` output as geometry with atlas addresses (glyph
atlases included), clipped with the painter's clip rect, and an engine `nk_user_font` over
`font`. *Exit:* a warlords-style UI panel on its own layer over the world.

*Designed 2026-12-09/10* (render_model.md R59): neutrino builds on lib_nuklearpp's core and
toolkit, its sdlpp backend off, as a core subsystem behind `NEUTRINO_WITH_UI`. A scene
declares a UI as it declares layers, `ui_id declare_ui(const ui_config&)`, with a layer of
its own. The engine feeds it events before the scene, keeps from the game what it claims
(events, and the input snapshot's buttons and keys), maps the mouse through the layer's
style, and starts text input through sdlpp. Games write views, classes deriving `ui_view`
with `build(ui_frame&)`, shown with `ui(id).show(view)` or made with
`ui(id).open<T>(args...)`; the engine builds them after `fixed_update` and before
`render()`, `render()` may add windows inline with `WITH_UI(id, ui) { ... }`, and after it
the engine ends the frame and draws it on the UI's layer by walking Nuklear's command list
with the painter (not `nk_convert`): lines, rectangles and polylines with `line_params`,
curves and arcs with `draw_curves.hh`, polygons with `fill_polygon`, multi-colour rectangles
with `draw_geometry`, text with `draw_text`, images with `draw_picture` (tinted), scissors
as the painter's clip. `ui_config` holds the UI scale, the default font and the theme; a
`font_id` is a font wherever lib_nuklearpp takes one (an application-wide `nk_user_font` per
font and layout params, needing only `measure`). Widgets are written the lib_nuklearpp way
(`nkx::custom_widget`, its `nkx::canvas`, styles, toolkit painters); `draw_in(widget, fn)` runs
engine drawing at once into a target the cell's size, shown as an image in the frame's
order. Images are atlas pictures: an `atlas_address` is accepted wherever lib_nuklearpp
takes an image (through concepts added to lib_nuklearpp, which also take engine handles as
ids, any point and rectangle type in style fields and enums as choices, and refuse world-
and window-space coordinates), drawn with `draw_picture`, and stays valid across a device
reset; the scene's layers are images by `layer_id`; game textures are not.

*Exit (agreed 2026-12-10):* drawing tutorial 14 and its page, checked in a real window: a
scrolling world map with a Win3.1-style side panel on the UI's layer at UI scale 2. The
panel is a `ui_view` class: buttons and icons from an atlas (an `atlas_address` passed as it
is), titles in a `font_id`, a text field, and a minimap drawn with `draw_in` or kept on an
on-demand layer and shown by `layer_id`; `render()` adds an inline `WITH_UI` info window. A
click on the panel or typing in the field never reaches the world; a click beside the panel
scrolls the map. Headless tests: input claims and the masked input snapshot, the mouse
mapped through the layer's style and the UI scale, Nuklear's commands drawn by the painter
(pixel tests), and a forced device reset keeping the images and fonts. The lib_nuklearpp
changes (R59's concepts) come first.

*Status 2026-12-10:* built behind the CMake option `NEUTRINO_NEUTRINO_ENABLE_UI` (code
tests `NEUTRINO_WITH_UI` from `<neutrino/neutrino_config.h>`; the design above names the
macro), with its headless tests (`test/ui/test_ui.cc`) and drawing tutorial 14
(`tutorials/drawing/14_ui_panel.cc`, page `website/docs/tutorial/drawing/14-ui-panel.md`), run
headless with scripted input. *Met 2026-12-11: RM8 is done,* tutorial 14 checked in a real
window. What the implementation settles (where the frame is built and ended, which UIs take
input, a text field's keys, images drawn with `draw_geometry` rather than `draw_picture`,
`draw_in`'s state, strokes, the input-method area, the open same-frame click) is in
render_model.md R59, *Built 2026-12-10*.

### RM11 — Maps on the painter

Split off RM2 by the user on 2026-12-17, to be designed in its turn; on 2026-12-19 the user
moved everything about the world here, as the world will be refactored. It holds:
- the world renderer's types (S17, moved from RM2 step 6): a tileset's tiles as an atlas,
  its animated tiles as sprites, and their time from the game, passed to `draw` or advanced
  (`advance(dt)` keeps the time inside each cycle; a total passed to `draw` loses float
  precision over long play); then the rest of the old sprite layer goes
  (sprite_layer_plan.md §3). It already lives in `video/world/`: on 2026-12-19 the user
  had it moved there, its draw calls, builders and manager internal, and `render_bundle`
  merged into `tileset_bundle`, so `video/sprite/` holds only the new layer. What of it
  only tests used went the same day (sprite_layer_plan.md §3): a state now always plays an
  animation, and a sheet has no names;
- `world_renderer` drawing one map layer at a time and single objects, so a game draws
  between map layers and sorts map objects with its actors;
- turning the camera's `visible_world_bounds` into cells (the internal `visible_cell_bounds`
  today);
- the map through the painter's camera: `world_renderer::draw` projects with a viewport of
  its own and rounds tile corners, so a `world_pos` draw lines up with its tiles only with a
  viewport the size of the target, and to the rounding;
- map layer offsets;
- map layer opacity and tint, documented on `world_layer_header` but never applied;
- the shape of `world_tileset`;
- `resource_cache`, the tile cache: whether a level switch needs it at all, once an atlas is
  owned as a texture is;
- what is left of `world_sprite_integration.md`.

### RM12 — The window is the engine's

Split off RM2 (its step 7) by the user on 2026-12-19, and designed with the user on
2026-12-20, who narrowed it to the window: `get_renderer()` stays public (R1 amended), the
escape hatch for the rare effect the engine cannot provide. No game, tutorial, example or
demo called either. Decided and built 2026-12-20:
- `get_window()` leaves the public API, with the `window` alias and `application`'s
  protected re-export. It keeps its name in an internal header, `video/window_access.hh`,
  as `register_atlas` did, for the engine and the tests (five test files; simplex's entry
  test links only the public library and reaches the window through `get_renderer()`).
- What a game used the window for is `window.hh`: `toggle_fullscreen()` and
  `is_fullscreen()` (moved from `device.hh`), `window_size()` / `set_window_size()` (window
  coordinates, as `application_config`), `set_window_title()` and `set_window_icon()`;
  `window_pixel_size()`, the drawable in pixels, followed (the user, 2026-12-20), in place
  of `get_renderer().get_output_size()`, which reports a bound texture's size on some
  renderers. `is_window_focused()` and `frame_rate()` (olc's `IsFocused`/`GetFPS`) joined
  them on 2026-12-25 (P3.15), with `application::on_close_requested()`, asked on a quit
  request (the close button, SIGINT, SIGTERM): false keeps the program running.
  `device.hh` keeps the rendering side; it cannot take an `image`, as the video layers put
  it below `image/`.
- The mouse pointer is `input/mouse_pointer.hh`: `set_mouse_pointer_visible()` /
  `is_mouse_pointer_visible()`; `set_mouse_pointer(image, anchor hotspot)`;
  `set_mouse_pointer(atlas_address)`, held by the picture's pivot, as `draw_picture()`
  holds it (the user, 2026-12-20); `set_mouse_pointer(sprite_id)`, held by the sprite's
  pivot, its frames of one size and one pivot, played by the window system on its own
  clock; `reset_mouse_pointer()`. Atlas pictures are read back from their atlas once, when
  called. Pictures are in render pixels, scaled to the window with nearest-neighbour
  filtering by the whole number of window coordinates a render pixel spans, and made again
  when that changes; an animation made again goes on from the frame it is on (SDL starts a
  new cursor at its first frame, so a pointer played once would play again). The engine
  keeps the pictures (`application_scoped`, R38), so the image, the sprite or the atlas can
  go.
- A refusal by the window system, or a read-back the renderer cannot do, is logged and the
  game goes on; a wrong argument fails ENFORCE.
- On SDL 3.4.22's software renderer a translucent atlas picture comes back opaque: its
  static textures are RLE-encoded, and the RLE blitter writes alpha 255 into an ARGB8888
  target. An SDL bug, open upstream, that hits every translucent textured draw into a target
  there; GL reads the pointer back right (checked 2026-12-20).
- lib_sdlpp gained `window::set_icon(const surface&)` and `set_default_cursor()`.

Open: `texture::adopt()` and `texture::native()`, which the user wants "flexible enough to
accept renderer and to work with the default renderer". Three readings were put to the user
on 2026-12-20: document the round trip through `get_renderer()`; a renderer parameter that
defaults to the application's; or a texture from another renderer copied onto the
application's.

*Exit:* nothing outside `src/` reaches the SDL window, the tests apart.

---

## 6. References

- [`render_model.md`](render_model.md) — the design record behind this guide.
- [`font_plan.md`](font_plan.md) — text (RM7);
  [`sprite_layer_plan.md`](archive/sprite_layer_plan.md) — sprites (RM2);
  [`images_atlases_sprites.md`](images_atlases_sprites.md) — atlas
  vocabulary.
- SDL 3.4 source (`cmake-build-*/_deps/sdl3-src/src/`):
  - `render/SDL_render.c` — `FlushRenderCommandsIfTextureNeeded` (340); `IsSupportedBlendMode`
    (1403); the flush in `SDL_SetRenderTarget` (2797); copies queued as geometry (4047);
    the software renderer's geometry path (4958) and its colour modulation (5203);
  - `render/gpu/SDL_render_gpu.c:1287` — merging consecutive draws (the same loop exists in
    every hardware backend);
  - `video/SDL_blit_slow.c:200–213` — alpha modulation in the premultiplied modes.
- lib_sdlpp: `include/simplex/mesh.hh`, `include/simplex/effects.hh`.
- J. Gregory, *Game Engine Architecture*, 3rd ed.: §11.2.7.3 (translucency forces
  back-to-front order).
